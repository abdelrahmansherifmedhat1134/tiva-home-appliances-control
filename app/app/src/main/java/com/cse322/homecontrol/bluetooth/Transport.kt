/*******************************************************************************
 * File   : Transport.kt
 * Layer  : Android app / bluetooth
 * Author : Omar Ahmed
 * Brief  : Common shape of the two ways to reach the module: classic
 *          Bluetooth serial (SPP, a real HC-05) and Bluetooth Low Energy
 *          (BLE serial modules sold as HC-05 / HM-10 / BT05 clones).
 ******************************************************************************/
package com.cse322.homecontrol.bluetooth

import android.bluetooth.BluetoothDevice

/**
 * Callbacks from a transport. All run on the main thread, and none arrive
 * after the transport's close() has been called.
 */
internal interface TransportEvents {
    fun onConnected()

    /** [report] has one line per method tried and the error it gave. */
    fun onConnectFailed(report: String)
    fun onLine(line: String)
    fun onDisconnected()
}

internal interface Transport {
    /** Short name used in the error report, e.g. "classic SPP" or "BLE". */
    val name: String

    /** Starts connecting; the result arrives through [events]. Main thread only. */
    fun connect(device: BluetoothDevice, events: TransportEvents)

    /** Queues one line (a '\n' is added). Returns false when not connected. Main thread only. */
    fun send(line: String): Boolean

    /** Disconnects without reporting onDisconnected. Main thread only. */
    fun close()

    /** close() and release threads. The transport is not used after this. */
    fun shutdown()
}
