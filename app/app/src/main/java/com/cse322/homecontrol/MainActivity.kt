/*******************************************************************************
 * File   : MainActivity.kt
 * Layer  : Android app / screen
 * Author : Omar Ahmed
 * Brief  : The only screen, drawn as a wall switch panel: connection, lamp
 *          and plug plates, temperature with its limit gauge, door, door log.
 *          It draws MainViewModel's state and forwards taps; the Bluetooth
 *          permission and device choice are handled here because they need an
 *          Activity.
 ******************************************************************************/
package com.cse322.homecontrol

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.PackageManager
import android.content.res.ColorStateList
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.text.InputType
import android.view.View
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.TextView
import android.widget.Toast
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.annotation.ColorRes
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.recyclerview.widget.LinearLayoutManager
import com.cse322.homecontrol.databinding.ActivityMainBinding
import com.cse322.homecontrol.protocol.Protocol
import com.google.android.material.card.MaterialCardView
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.textfield.TextInputEditText

class MainActivity : AppCompatActivity() {

    private lateinit var binding: ActivityMainBinding
    private val viewModel: MainViewModel by viewModels()
    private val logAdapter = DoorLogAdapter()
    private var alarmDialog: AlertDialog? = null
    private val alarmSound = AlarmSound()

    /** Limit chosen with the - / + buttons but not sent yet; null = no change. */
    private var limitDraft: Int? = null

    private val bluetoothAdapter: BluetoothAdapter?
        get() = getSystemService(BluetoothManager::class.java)?.adapter

    private val permissionRequest =
        registerForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
            if (granted) startConnect() else toast(getString(R.string.msg_permission_denied))
        }

    private val enableBluetooth =
        registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
            if (result.resultCode == RESULT_OK) startConnect()
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        binding = ActivityMainBinding.inflate(layoutInflater)
        setContentView(binding.root)
        applySystemBarPadding()

        if (savedInstanceState?.containsKey(KEY_LIMIT_DRAFT) == true) {
            limitDraft = savedInstanceState.getInt(KEY_LIMIT_DRAFT)
        }

        binding.doorLogList.layoutManager = LinearLayoutManager(this)
        binding.doorLogList.adapter = logAdapter

        binding.connectButton.setOnClickListener {
            if (viewModel.state.value?.link == LinkState.DISCONNECTED) startConnect()
            else viewModel.disconnect()
        }

        // A plate asks for the opposite of the confirmed relay state; it only
        // changes colour when the board's ACK arrives (Section 8.4).
        binding.lampPlate.setOnClickListener { viewModel.setLamp(viewModel.state.value?.lamp != true) }
        binding.plugPlate.setOnClickListener { viewModel.setPlug(viewModel.state.value?.plug != true) }

        binding.limitMinus.setOnClickListener { stepLimit(-1) }
        binding.limitPlus.setOnClickListener { stepLimit(+1) }
        binding.limitDraft.setOnClickListener { showLimitDialog() }
        binding.setLimitButton.setOnClickListener {
            limitDraft?.let { viewModel.setLimit(it.toString()) }
            limitDraft = null
            viewModel.state.value?.let(::render)
        }

        viewModel.state.observe(this, ::render)
        viewModel.doorLog.observe(this) { entries ->
            logAdapter.submit(entries)
            binding.doorLogEmpty.visibility = if (entries.isEmpty()) View.VISIBLE else View.GONE
        }
        viewModel.events.observe(this) { oneShot ->
            when (val event = oneShot.take()) {
                is UiEvent.Message -> toast(event.text)
                UiEvent.AlarmRaised -> showAlarmDialog()
                is UiEvent.ConnectFailed -> showConnectFailedDialog(event)
                null -> Unit
            }
        }
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        limitDraft?.let { outState.putInt(KEY_LIMIT_DRAFT, it) }
    }

    override fun onDestroy() {
        alarmSound.stop()
        alarmDialog?.dismiss()
        super.onDestroy()
    }

    // ---- connecting ---------------------------------------------------------

    /**
     * Checks Bluetooth, the permission and that it is on, then asks for the device.
     * Lint cannot see that hasConnectPermission() guards ACTION_REQUEST_ENABLE.
     */
    @SuppressLint("MissingPermission")
    private fun startConnect() {
        val adapter = bluetoothAdapter
        if (adapter == null) {
            toast(getString(R.string.msg_no_bluetooth))
            return
        }
        if (!hasConnectPermission()) {
            permissionRequest.launch(Manifest.permission.BLUETOOTH_CONNECT)
            return
        }
        if (!adapter.isEnabled) {
            enableBluetooth.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE))
            return
        }
        showDevicePicker(adapter)
    }

    /** Android 12+ needs BLUETOOTH_CONNECT at run time; older versions grant it at install. */
    private fun hasConnectPermission(): Boolean =
        Build.VERSION.SDK_INT < Build.VERSION_CODES.S ||
            ContextCompat.checkSelfPermission(this, Manifest.permission.BLUETOOTH_CONNECT) ==
            PackageManager.PERMISSION_GRANTED

    /** Lists the paired devices, HC-05 style names first. Only called after hasConnectPermission(). */
    @SuppressLint("MissingPermission")
    private fun showDevicePicker(adapter: BluetoothAdapter) {
        val devices: List<Pair<BluetoothDevice, String>> = adapter.bondedDevices
            .map { it to (it.name ?: it.address) }
            .sortedWith(compareByDescending<Pair<BluetoothDevice, String>> { it.second.startsWith("HC") }
                .thenBy { it.second })

        if (devices.isEmpty()) {
            MaterialAlertDialogBuilder(this)
                .setTitle(R.string.pair_title)
                .setMessage(R.string.pair_message)
                .setPositiveButton(R.string.pair_open_settings) { _, _ ->
                    startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS))
                }
                .setNegativeButton(android.R.string.cancel, null)
                .show()
            return
        }

        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.choose_device)
            // The address tells apart two modules with the same name.
            .setItems(devices.map { "${it.second}\n${it.first.address}" }.toTypedArray()) { _, which ->
                val (device, name) = devices[which]
                viewModel.connect(device, name, device.address)
            }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    // ---- drawing ------------------------------------------------------------

    private fun render(state: UiState) {
        val connected = state.link == LinkState.CONNECTED

        binding.connectionStatus.text = when (state.link) {
            LinkState.DISCONNECTED -> getString(R.string.status_disconnected)
            LinkState.CONNECTING -> getString(R.string.status_connecting, state.deviceName)
            LinkState.CONNECTED -> getString(R.string.status_connected, state.deviceName)
        }
        binding.connectionDot.backgroundTintList =
            tint(if (connected) R.color.connected else R.color.ink_muted)
        binding.connectButton.setText(
            if (state.link == LinkState.DISCONNECTED) R.string.connect else R.string.disconnect
        )
        binding.connectButton.isEnabled = state.link != LinkState.CONNECTING

        renderPlate(
            binding.lampPlate, binding.lampIcon, binding.lampName, binding.lampState,
            R.string.lamp, state.lamp, state.lampPending, connected,
            R.color.lamp_on_bg, R.color.lamp_on_ink, R.color.bulb_on,
        )
        binding.lampGlow.visibility = if (state.lamp == true) View.VISIBLE else View.INVISIBLE

        renderPlate(
            binding.plugPlate, binding.plugIcon, binding.plugName, binding.plugState,
            R.string.plug, state.plug, state.plugPending, connected,
            R.color.plug_on_bg, R.color.plug_on_ink, R.color.plug_on_ink,
        )

        binding.temperatureValue.text = state.temperature ?: getString(R.string.unknown)
        binding.temperatureValue.setTextColor(color(if (state.alarm) R.color.alert else R.color.ink))
        binding.temperatureGauge.temperatureTenths = state.temperatureTenths
        val shownLimit = limitDraft ?: state.limit
        binding.temperatureGauge.limit = shownLimit
        binding.temperatureGauge.alarm = state.alarm

        binding.limitDraft.text = getString(R.string.limit_value, shownLimit)
        binding.setLimitButton.isEnabled = limitDraft != null && limitDraft != state.limit

        binding.doorValue.text = getString(
            when (state.doorOpen) {
                true -> R.string.door_open
                false -> R.string.door_closed
                null -> R.string.unknown
            }
        )
        binding.doorIcon.imageTintList = tint(if (state.doorOpen == true) R.color.ink else R.color.ink_muted)

        binding.alarmBanner.visibility = if (state.alarm) View.VISIBLE else View.GONE
        if (!state.alarm) {
            alarmSound.stop()           // ALARM:0 (or disconnect): silence at once
            alarmDialog?.dismiss()
        }
    }

    /** One switch plate: plain when off or unknown, filled in its own colour when on. */
    private fun renderPlate(
        plate: MaterialCardView,
        icon: ImageView,
        name: TextView,
        stateText: TextView,
        nameRes: Int,
        on: Boolean?,
        pending: Boolean,
        connected: Boolean,
        @ColorRes onBg: Int,
        @ColorRes onInk: Int,
        @ColorRes onIcon: Int,
    ) {
        val isOn = on == true
        plate.setCardBackgroundColor(color(if (isOn) onBg else R.color.plate))
        plate.strokeColor = color(if (isOn) onBg else R.color.plate_stroke)
        icon.imageTintList = tint(if (isOn) onIcon else R.color.ink_muted)
        name.setTextColor(color(if (isOn) onInk else R.color.ink_muted))
        stateText.setTextColor(color(if (isOn) onInk else R.color.ink))

        val stateLabel = getString(
            when {
                pending -> R.string.state_switching
                on == null -> R.string.unknown
                isOn -> R.string.state_on
                else -> R.string.state_off
            }
        )
        stateText.text = stateLabel
        plate.contentDescription = getString(R.string.plate_description, getString(nameRes), stateLabel)

        plate.isEnabled = connected && !pending
        plate.alpha = when {
            !connected -> 0.55f
            pending -> 0.8f
            else -> 1f
        }
    }

    // ---- limit --------------------------------------------------------------

    private fun stepLimit(delta: Int) {
        val base = limitDraft ?: viewModel.state.value?.limit ?: Protocol.DEFAULT_LIMIT
        limitDraft = (base + delta).coerceIn(Protocol.LIMIT_MIN, Protocol.LIMIT_MAX)
        viewModel.state.value?.let(::render)
    }

    /** Typing a value sets it at once, like tapping "Set limit". */
    private fun showLimitDialog() {
        val input = TextInputEditText(this).apply {
            inputType = InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_FLAG_SIGNED
            setText((limitDraft ?: viewModel.state.value?.limit ?: Protocol.DEFAULT_LIMIT).toString())
            selectAll()
        }
        val margin = (20 * resources.displayMetrics.density).toInt()
        val container = FrameLayout(this).apply {
            setPadding(margin, margin / 2, margin, 0)
            addView(input)
        }
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.limit_dialog_title)
            .setView(container)
            .setPositiveButton(R.string.set_limit) { _, _ ->
                limitDraft = null
                viewModel.setLimit(input.text?.toString().orEmpty())
            }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    // ---- small helpers ------------------------------------------------------

    /**
     * REQ-LIM-03: a dialog on top of the red banner and a loud repeating alarm
     * tone, so the alert is not missed. "Silence" stops the tone; the banner
     * stays until the board sends ALARM:0.
     */
    private fun showAlarmDialog() {
        alarmDialog?.dismiss()
        val state = viewModel.state.value ?: return
        alarmSound.start()
        alarmDialog = MaterialAlertDialogBuilder(this)
            .setTitle(R.string.alarm_title)
            .setMessage(getString(R.string.alarm_message, state.temperature ?: "?", state.limit))
            .setPositiveButton(R.string.alarm_silence) { _, _ -> alarmSound.stop() }
            .setOnDismissListener { alarmSound.stop() }
            .show()
    }

    /** Shows why each connection method failed, with a button to copy it for a bug report. */
    private fun showConnectFailedDialog(event: UiEvent.ConnectFailed) {
        val details = getString(
            R.string.connect_failed_details,
            event.deviceName,
            event.deviceAddress,
            Build.MANUFACTURER,
            Build.MODEL,
            Build.VERSION.RELEASE,
            Build.VERSION.SDK_INT,
            event.report,
        )
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.connect_failed_title)
            .setMessage(details)
            .setPositiveButton(android.R.string.ok, null)
            .setNeutralButton(R.string.copy) { _, _ ->
                val clipboard = getSystemService(ClipboardManager::class.java)
                clipboard?.setPrimaryClip(ClipData.newPlainText(getString(R.string.connect_failed_title), details))
                toast(getString(R.string.msg_copied))
            }
            .show()
    }

    /** Pads the screen so nothing hides under the status bar, navigation bar or keyboard. */
    private fun applySystemBarPadding() {
        ViewCompat.setOnApplyWindowInsetsListener(binding.root) { view, insets ->
            val bars = insets.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.ime())
            view.setPadding(bars.left, bars.top, bars.right, bars.bottom)
            WindowInsetsCompat.CONSUMED
        }
    }

    private fun color(@ColorRes res: Int): Int = ContextCompat.getColor(this, res)

    private fun tint(@ColorRes res: Int): ColorStateList = ColorStateList.valueOf(color(res))

    private fun toast(text: String) {
        Toast.makeText(this, text, Toast.LENGTH_SHORT).show()
    }

    private companion object {
        const val KEY_LIMIT_DRAFT = "limit_draft"
    }
}
