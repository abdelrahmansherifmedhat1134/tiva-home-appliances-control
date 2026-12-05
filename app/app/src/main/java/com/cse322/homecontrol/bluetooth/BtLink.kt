/*******************************************************************************
 * File   : BtLink.kt
 * Layer  : Android app / bluetooth
 * Author : Omar Ahmed
 * Brief  : Classic Bluetooth serial (SPP) link to the HC-05 (REQ-APP-06).
 *          Connecting and reading run on background threads, writing on a
 *          single writer thread, and every callback is delivered on the main
 *          thread. Lines are sent with '\n' and received through LineAssembler.
 ******************************************************************************/
package com.cse322.homecontrol.bluetooth

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothSocket
import android.os.Handler
import android.os.Looper
import androidx.annotation.MainThread
import com.cse322.homecontrol.protocol.LineAssembler
import com.cse322.homecontrol.protocol.Protocol
import java.io.IOException
import java.util.UUID
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors
import kotlin.concurrent.thread

class BtLink(private val listener: Listener) {

    /** All callbacks run on the main thread. */
    interface Listener {
        fun onConnected()
        /** [report] has one line per method tried and the error it gave. */
        fun onConnectFailed(report: String)
        fun onLine(line: String)
        fun onDisconnected()
    }

    private val mainHandler = Handler(Looper.getMainLooper())
    private val writer: ExecutorService = Executors.newSingleThreadExecutor()

    @Volatile
    private var socket: BluetoothSocket? = null

    /**
     * Increased on every connect and close (main thread only). A background
     * thread posts its callbacks with the session it started in, and they are
     * dropped if the session has changed, so a closed link never reports.
     */
    private var session = 0

    /** Opens a connection to a paired device. The caller has checked BLUETOOTH_CONNECT. */
    @MainThread
    @SuppressLint("MissingPermission")
    fun connect(device: BluetoothDevice) {
        close()
        val mySession = session

        thread(name = "bt-connect") {
            val opened = try {
                openSocket(device)
            } catch (e: ConnectFailedException) {
                post(mySession) { listener.onConnectFailed(e.message.orEmpty()) }
                return@thread
            }
            mainHandler.post {
                if (mySession == session) {
                    socket = opened
                    listener.onConnected()
                } else {
                    // close() was called while connecting: drop this socket.
                    closeQuietly(opened)
                }
            }
            readLoop(opened, mySession)
        }
    }

    /** Queues one line for sending. Returns false when not connected. */
    fun send(line: String): Boolean {
        val current = socket ?: return false
        writer.execute {
            try {
                current.outputStream.write((line + "\n").toByteArray(Charsets.US_ASCII))
                current.outputStream.flush()
            } catch (e: IOException) {
                // Closing the socket ends the read loop, which reports the disconnect.
                closeQuietly(current)
            }
        }
        return true
    }

    /** Closes the connection without reporting onDisconnected. */
    @MainThread
    fun close() {
        session++
        socket?.let(::closeQuietly)
        socket = null
    }

    /** Closes the connection and stops the writer thread. Do not reuse after this. */
    @MainThread
    fun shutdown() {
        close()
        writer.shutdown()
    }

    @SuppressLint("MissingPermission")
    private fun openSocket(device: BluetoothDevice): BluetoothSocket {
        val uuid = UUID.fromString(Protocol.SPP_UUID)

        // Tried in order until one connects. The first is the standard way.
        // Some phone and HC-05 pairs fail it with "read failed, socket might
        // closed or timeout, read ret: -1" because the phone cannot look up
        // the serial service on the module; the last way skips that lookup
        // and opens RFCOMM channel 1, where the HC-05 always listens.
        val attempts: List<Pair<String, () -> BluetoothSocket>> = listOf(
            "secure SPP" to { device.createRfcommSocketToServiceRecord(uuid) },
            "insecure SPP" to { device.createInsecureRfcommSocketToServiceRecord(uuid) },
            "channel 1" to { createSocketOnChannel1(device) },
        )

        // One line per failed method, shown to the user when all of them fail.
        val report = StringBuilder()
        for ((index, attempt) in attempts.withIndex()) {
            val (label, create) = attempt
            if (index > 0) Thread.sleep(RETRY_PAUSE_MS)   // let the failed socket finish closing
            var candidate: BluetoothSocket? = null
            try {
                candidate = create()
                candidate.connect()
                return candidate
            } catch (e: Exception) {
                // Exception, not only IOException: a SecurityException or a
                // reflection error must end up in the report, not crash the app.
                candidate?.let(::closeQuietly)
                report.append("${index + 1}. $label: ${e.javaClass.simpleName}: ${e.message}\n")
            }
        }
        throw ConnectFailedException(report.toString().trim())
    }

    /**
     * BluetoothDevice.createRfcommSocket(int) is a hidden Android method, reached
     * by reflection. It is the widely used fallback for HC-05 modules, but it is
     * not public API, so any failure is turned into an IOException.
     */
    @SuppressLint("DiscouragedPrivateApi")
    private fun createSocketOnChannel1(device: BluetoothDevice): BluetoothSocket = try {
        val method = device.javaClass.getMethod("createRfcommSocket", Int::class.javaPrimitiveType)
        method.invoke(device, 1) as BluetoothSocket
    } catch (e: ReflectiveOperationException) {
        throw IOException("Channel 1 fallback not available on this phone", e)
    } catch (e: ClassCastException) {
        throw IOException("Channel 1 fallback not available on this phone", e)
    }

    private fun readLoop(current: BluetoothSocket, mySession: Int) {
        val assembler = LineAssembler()
        val buffer = ByteArray(READ_BUFFER_SIZE)
        try {
            val input = current.inputStream
            while (true) {
                val count = input.read(buffer)
                if (count < 0) break
                for (line in assembler.feed(buffer, count)) {
                    post(mySession) { listener.onLine(line) }
                }
            }
        } catch (e: IOException) {
            // Link lost or closed: fall through and report it.
        } finally {
            closeQuietly(current)
            post(mySession) {
                socket = null
                listener.onDisconnected()
            }
        }
    }

    private fun post(mySession: Int, block: () -> Unit) {
        mainHandler.post {
            if (mySession == session) block()
        }
    }

    private fun closeQuietly(target: BluetoothSocket) {
        try {
            target.close()
        } catch (e: IOException) {
            // Nothing useful to do: the socket is unusable either way.
        }
    }

    /** All connection methods failed; the message lists each one's error. */
    class ConnectFailedException(report: String) : IOException(report)

    private companion object {
        const val READ_BUFFER_SIZE = 256
        const val RETRY_PAUSE_MS = 300L
    }
}
