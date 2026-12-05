/*******************************************************************************
 * File   : BtLink.kt
 * Layer  : Android app / bluetooth
 * Author : Omar Ahmed
 * Brief  : The app's link to the module (REQ-APP-06). Chooses the transport
 *          from the device type Android reports: classic SPP for a genuine
 *          HC-05, BLE for BLE modules sold under the same name, and both in
 *          turn (classic first) when the type is not known. Callbacks run on
 *          the main thread.
 ******************************************************************************/
package com.cse322.homecontrol.bluetooth

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.content.Context
import androidx.annotation.MainThread

class BtLink(context: Context, private val listener: Listener) {

    /** All callbacks run on the main thread. */
    interface Listener {
        fun onConnected()

        /** [report] lists every method tried and the error it gave. */
        fun onConnectFailed(report: String)
        fun onLine(line: String)
        fun onDisconnected()
    }

    private val classic = ClassicSppTransport()
    private val ble = BleSerialTransport(context)
    private var active: Transport? = null

    /** Opens a connection to a paired device. The caller has checked BLUETOOTH_CONNECT. */
    @MainThread
    @SuppressLint("MissingPermission")
    fun connect(device: BluetoothDevice) {
        close()
        val type = device.type
        val plan = when (type) {
            BluetoothDevice.DEVICE_TYPE_CLASSIC -> listOf(classic)
            BluetoothDevice.DEVICE_TYPE_LE -> listOf(ble)
            else -> listOf(classic, ble)   // DUAL or UNKNOWN
        }
        tryTransport(device, plan, 0, "Device type: ${typeName(type)}\n")
    }

    /** Queues one line for sending. Returns false when not connected. */
    @MainThread
    fun send(line: String): Boolean = active?.send(line) ?: false

    /** Closes the connection without reporting onDisconnected. */
    @MainThread
    fun close() {
        active?.close()
        active = null
    }

    /** Closes the connection and stops background threads. Do not reuse after this. */
    @MainThread
    fun shutdown() {
        close()
        classic.shutdown()
        ble.shutdown()
    }

    private fun tryTransport(device: BluetoothDevice, plan: List<Transport>, index: Int, reportSoFar: String) {
        val transport = plan[index]
        active = transport
        transport.connect(device, object : TransportEvents {
            override fun onConnected() = listener.onConnected()

            override fun onConnectFailed(report: String) {
                val report2 = reportSoFar + report + "\n"
                if (index + 1 < plan.size) {
                    tryTransport(device, plan, index + 1, report2)
                } else {
                    active = null
                    listener.onConnectFailed(report2.trim())
                }
            }

            override fun onLine(line: String) = listener.onLine(line)

            override fun onDisconnected() {
                active = null
                listener.onDisconnected()
            }
        })
    }

    private fun typeName(type: Int): String = when (type) {
        BluetoothDevice.DEVICE_TYPE_CLASSIC -> "classic"
        BluetoothDevice.DEVICE_TYPE_LE -> "BLE"
        BluetoothDevice.DEVICE_TYPE_DUAL -> "dual (classic + BLE)"
        else -> "unknown"
    }
}
