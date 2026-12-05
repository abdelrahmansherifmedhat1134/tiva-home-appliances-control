/*******************************************************************************
 * File   : MainActivity.kt
 * Layer  : Android app / screen
 * Author : Omar Ahmed
 * Brief  : The only screen: connection, lamp and plug switches, door and
 *          temperature, limit and alert, door log. It draws MainViewModel's
 *          state and forwards taps; the Bluetooth permission and device
 *          choice are handled here because they need an Activity.
 ******************************************************************************/
package com.cse322.homecontrol

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.view.View
import android.view.inputmethod.EditorInfo
import android.widget.Toast
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.recyclerview.widget.LinearLayoutManager
import com.cse322.homecontrol.databinding.ActivityMainBinding
import com.google.android.material.dialog.MaterialAlertDialogBuilder

class MainActivity : AppCompatActivity() {

    private lateinit var binding: ActivityMainBinding
    private val viewModel: MainViewModel by viewModels()
    private val logAdapter = DoorLogAdapter()
    private var alarmDialog: AlertDialog? = null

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

        binding.doorLogList.layoutManager = LinearLayoutManager(this)
        binding.doorLogList.adapter = logAdapter

        binding.connectButton.setOnClickListener {
            if (viewModel.state.value?.link == LinkState.DISCONNECTED) startConnect()
            else viewModel.disconnect()
        }

        // setOnClickListener fires only for user taps, not when render() sets
        // isChecked. The switch is put back at once: it moves when the ACK arrives.
        binding.lampSwitch.setOnClickListener {
            val wanted = binding.lampSwitch.isChecked
            binding.lampSwitch.isChecked = !wanted
            viewModel.setLamp(wanted)
        }
        binding.plugSwitch.setOnClickListener {
            val wanted = binding.plugSwitch.isChecked
            binding.plugSwitch.isChecked = !wanted
            viewModel.setPlug(wanted)
        }

        binding.setLimitButton.setOnClickListener { submitLimit() }
        binding.limitInput.setOnEditorActionListener { _, actionId, _ ->
            if (actionId == EditorInfo.IME_ACTION_DONE) {
                submitLimit()
                true
            } else {
                false
            }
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
                null -> Unit
            }
        }
    }

    override fun onDestroy() {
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
            .setItems(devices.map { it.second }.toTypedArray()) { _, which ->
                val (device, name) = devices[which]
                viewModel.connect(device, name)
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
        binding.connectButton.setText(
            if (state.link == LinkState.DISCONNECTED) R.string.connect else R.string.disconnect
        )
        binding.connectButton.isEnabled = state.link != LinkState.CONNECTING

        binding.lampSwitch.isChecked = state.lamp == true
        binding.lampSwitch.isEnabled = connected && !state.lampPending
        binding.lampPending.visibility = if (state.lampPending) View.VISIBLE else View.INVISIBLE

        binding.plugSwitch.isChecked = state.plug == true
        binding.plugSwitch.isEnabled = connected && !state.plugPending
        binding.plugPending.visibility = if (state.plugPending) View.VISIBLE else View.INVISIBLE

        binding.doorValue.text = getString(
            when (state.doorOpen) {
                true -> R.string.door_open
                false -> R.string.door_closed
                null -> R.string.unknown
            }
        )
        binding.temperatureValue.text =
            state.temperature?.let { getString(R.string.temperature_value, it) } ?: getString(R.string.unknown)

        binding.limitCurrent.text = getString(R.string.limit_current, state.limit)
        binding.alarmBanner.visibility = if (state.alarm) View.VISIBLE else View.GONE
        if (!state.alarm) alarmDialog?.dismiss()
    }

    private fun submitLimit() {
        viewModel.setLimit(binding.limitInput.text?.toString().orEmpty())
        binding.limitInput.clearFocus()
    }

    /** REQ-LIM-03: a dialog on top of the red banner, so the alert is not missed. */
    private fun showAlarmDialog() {
        alarmDialog?.dismiss()
        val state = viewModel.state.value ?: return
        alarmDialog = MaterialAlertDialogBuilder(this)
            .setTitle(R.string.alarm_title)
            .setMessage(getString(R.string.alarm_message, state.temperature ?: "?", state.limit))
            .setPositiveButton(android.R.string.ok, null)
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

    private fun toast(text: String) {
        Toast.makeText(this, text, Toast.LENGTH_SHORT).show()
    }
}
