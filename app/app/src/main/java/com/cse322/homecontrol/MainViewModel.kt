/*******************************************************************************
 * File   : MainViewModel.kt
 * Layer  : Android app / screen logic
 * Author : Omar Ahmed
 * Brief  : Keeps the connection and the screen state, so both survive screen
 *          rotation. Applies every board line to the state and sends the
 *          user's commands (uart_protocol.md Section 8).
 ******************************************************************************/
package com.cse322.homecontrol

import android.app.Application
import android.bluetooth.BluetoothDevice
import android.content.Context
import android.os.Handler
import android.os.Looper
import androidx.core.content.edit
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.LiveData
import androidx.lifecycle.MutableLiveData
import com.cse322.homecontrol.bluetooth.BtLink
import com.cse322.homecontrol.data.DoorChangeFilter
import com.cse322.homecontrol.data.DoorEvent
import com.cse322.homecontrol.data.DoorLogStore
import com.cse322.homecontrol.protocol.BoardMessage
import com.cse322.homecontrol.protocol.Command
import com.cse322.homecontrol.protocol.Protocol
import java.io.File

enum class LinkState { DISCONNECTED, CONNECTING, CONNECTED }

/** Everything the screen shows. null means "not known yet". */
data class UiState(
    val link: LinkState = LinkState.DISCONNECTED,
    val deviceName: String? = null,
    val lamp: Boolean? = null,
    val plug: Boolean? = null,
    val lampPending: Boolean = false,
    val plugPending: Boolean = false,
    val doorOpen: Boolean? = null,
    val temperature: String? = null,
    val temperatureTenths: Int? = null,
    val alarm: Boolean = false,
    val limit: Int = Protocol.DEFAULT_LIMIT,
)

/** One-time things the screen must show once (not on rotation again). */
sealed interface UiEvent {
    data class Message(val text: String) : UiEvent
    data object AlarmRaised : UiEvent

    /** All connection methods failed: [report] lists each method's error. */
    data class ConnectFailed(val deviceName: String, val deviceAddress: String, val report: String) : UiEvent
}

/** Wraps a UiEvent so it is handled only once. */
class OneShot<out T>(private val content: T) {
    private var handled = false

    fun take(): T? {
        if (handled) return null
        handled = true
        return content
    }
}

class MainViewModel(app: Application) : AndroidViewModel(app), BtLink.Listener {

    private val prefs = app.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
    private val link = BtLink(app, this)
    private val doorFilter = DoorChangeFilter()
    private val logStore = DoorLogStore(File(app.filesDir, DOOR_LOG_FILE))
    private val handler = Handler(Looper.getMainLooper())

    private val _state = MutableLiveData(UiState(limit = prefs.getInt(KEY_LIMIT, Protocol.DEFAULT_LIMIT)))
    val state: LiveData<UiState> = _state

    /** Newest entry first. */
    private val _doorLog = MutableLiveData(logStore.load().asReversed())
    val doorLog: LiveData<List<DoorEvent>> = _doorLog

    private val _events = MutableLiveData<OneShot<UiEvent>>()
    val events: LiveData<OneShot<UiEvent>> = _events

    /** Limit the user just set, to confirm it when its ACK arrives. */
    private var limitAwaitingAck: Int? = null

    private val lampTimeout = Runnable { onAckTimeout(isLamp = true) }
    private val plugTimeout = Runnable { onAckTimeout(isLamp = false) }

    private val current: UiState get() = _state.value ?: UiState()

    private fun update(change: (UiState) -> UiState) {
        _state.value = change(current)
    }

    private fun emit(event: UiEvent) {
        _events.value = OneShot(event)
    }

    private fun message(resId: Int, vararg args: Any) {
        emit(UiEvent.Message(getApplication<Application>().getString(resId, *args)))
    }

    // ---- user actions -------------------------------------------------------

    /** Device chosen by the user, kept for the error report. */
    private var deviceAddress = ""

    fun connect(device: BluetoothDevice, name: String, address: String) {
        deviceAddress = address
        cancelAckTimeouts()
        update { UiState(link = LinkState.CONNECTING, deviceName = name, limit = it.limit) }
        link.connect(device)
    }

    fun disconnect() {
        link.close()
        resetAfterDisconnect()
    }

    /** REQ-APP-01: the switch follows the board's ACK, not the tap (Section 8.4). */
    fun setLamp(on: Boolean) {
        if (current.link != LinkState.CONNECTED || current.lampPending) return
        if (link.send(Command.Lamp(on).line)) {
            update { it.copy(lampPending = true) }
            handler.postDelayed(lampTimeout, ACK_TIMEOUT_MS)
        }
    }

    fun setPlug(on: Boolean) {
        if (current.link != LinkState.CONNECTED || current.plugPending) return
        if (link.send(Command.Plug(on).line)) {
            update { it.copy(plugPending = true) }
            handler.postDelayed(plugTimeout, ACK_TIMEOUT_MS)
        }
    }

    /** REQ-APP-04: saves the limit and sends it if connected. */
    fun setLimit(text: String) {
        val limit = Protocol.parseLimit(text.trim())
        if (limit == null) {
            message(R.string.msg_limit_invalid, Protocol.LIMIT_MIN, Protocol.LIMIT_MAX)
            return
        }
        prefs.edit { putInt(KEY_LIMIT, limit) }
        update { it.copy(limit = limit) }

        if (current.link == LinkState.CONNECTED && link.send(Command.Limit(limit).line)) {
            limitAwaitingAck = limit
        } else {
            message(R.string.msg_limit_saved_offline, limit)
        }
    }

    // ---- link callbacks (main thread) ---------------------------------------

    override fun onConnected() {
        doorFilter.reset()
        update { it.copy(link = LinkState.CONNECTED) }
        // REQ-APP-06: ask the full state, then give the board the user's limit.
        link.send(Command.Status.line)
        link.send(Command.Limit(current.limit).line)
    }

    override fun onConnectFailed(report: String) {
        val name = current.deviceName.orEmpty()
        resetAfterDisconnect()
        emit(UiEvent.ConnectFailed(name, deviceAddress, report))
    }

    override fun onDisconnected() {
        resetAfterDisconnect()
        message(R.string.msg_connection_lost)
    }

    override fun onLine(line: String) {
        when (val msg = Protocol.parseBoardLine(line)) {
            is BoardMessage.Temperature ->   // REQ-APP-03
                update { it.copy(temperature = msg.text, temperatureTenths = msg.tenths) }
            is BoardMessage.Door -> onDoor(msg.open)
            is BoardMessage.Alarm -> onAlarm(msg.active)
            is BoardMessage.Lamp -> update { it.copy(lamp = msg.on) }
            is BoardMessage.Plug -> update { it.copy(plug = msg.on) }
            is BoardMessage.Ack -> onAck(msg.command)
            null -> Unit   // unknown lines are ignored (Section 8.3)
        }
    }

    // ---- helpers ------------------------------------------------------------

    /** REQ-APP-02, REQ-DOR-03 / REQ-APP-05: show the state, log real changes. */
    private fun onDoor(open: Boolean) {
        update { it.copy(doorOpen = open) }
        if (!doorFilter.isChange(open)) return

        val event = DoorEvent(System.currentTimeMillis(), open)   // phone clock
        if (!logStore.append(event)) message(R.string.msg_log_write_failed)
        _doorLog.value = listOf(event) + (_doorLog.value ?: emptyList())
    }

    /** REQ-LIM-03: alert on ALARM:1, clear on ALARM:0. */
    private fun onAlarm(active: Boolean) {
        val wasActive = current.alarm
        update { it.copy(alarm = active) }
        if (active && !wasActive) emit(UiEvent.AlarmRaised)
    }

    private fun onAck(command: Command) {
        when (command) {
            is Command.Lamp -> {
                handler.removeCallbacks(lampTimeout)
                update { it.copy(lamp = command.on, lampPending = false) }
            }
            is Command.Plug -> {
                handler.removeCallbacks(plugTimeout)
                update { it.copy(plug = command.on, plugPending = false) }
            }
            is Command.Limit -> if (command.celsius == limitAwaitingAck) {
                limitAwaitingAck = null
                message(R.string.msg_limit_confirmed, command.celsius)
            }
            Command.Status -> Unit
        }
    }

    private fun onAckTimeout(isLamp: Boolean) {
        update { if (isLamp) it.copy(lampPending = false) else it.copy(plugPending = false) }
        message(R.string.msg_no_reply)
    }

    private fun cancelAckTimeouts() {
        handler.removeCallbacks(lampTimeout)
        handler.removeCallbacks(plugTimeout)
    }

    /** Back to "not connected": keep the limit and the log, forget the rest. */
    private fun resetAfterDisconnect() {
        cancelAckTimeouts()
        limitAwaitingAck = null
        update { UiState(limit = it.limit) }
    }

    override fun onCleared() {
        cancelAckTimeouts()
        link.shutdown()
    }

    private companion object {
        const val PREFS_NAME = "home_control"
        const val KEY_LIMIT = "limit"
        const val DOOR_LOG_FILE = "door_log.txt"

        /** The board replies within about 25 ms; 2 s covers a slow link. */
        const val ACK_TIMEOUT_MS = 2000L
    }
}
