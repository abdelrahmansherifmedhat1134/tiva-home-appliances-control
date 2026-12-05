/*******************************************************************************
 * File   : ClassicSppTransport.kt
 * Layer  : Android app / bluetooth
 * Author : Omar Ahmed
 * Brief  : Classic Bluetooth serial port profile (SPP), used by a genuine
 *          HC-05. Connecting and reading run on background threads, writing
 *          on one writer thread; callbacks are posted to the main thread.
 ******************************************************************************/
package com.cse322.homecontrol.bluetooth

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothSocket
import android.os.Handler
import android.os.Looper
import com.cse322.homecontrol.protocol.LineAssembler
import com.cse322.homecontrol.protocol.Protocol
import java.io.IOException
import java.util.UUID
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors
import kotlin.concurrent.thread

@SuppressLint("MissingPermission") // the screen checks BLUETOOTH_CONNECT before connecting
internal class ClassicSppTransport : Transport {

    override val name = "classic SPP"

    private val mainHandler = Handler(Looper.getMainLooper())
    private val writer: ExecutorService = Executors.newSingleThreadExecutor()

    @Volatile
    private var socket: BluetoothSocket? = null

    /**
     * Increased on every connect and close (main thread only). Background
     * threads post callbacks with the session they started in; callbacks
     * from an old session are dropped, so a closed link never reports.
     */
    private var session = 0

    override fun connect(device: BluetoothDevice, events: TransportEvents) {
        close()
        val mySession = session

        thread(name = "bt-classic-connect") {
            val opened = try {
                openSocket(device)
            } catch (e: ConnectFailedException) {
                post(mySession) { events.onConnectFailed(e.message.orEmpty()) }
                return@thread
            }
            mainHandler.post {
                if (mySession == session) {
                    socket = opened
                    events.onConnected()
                } else {
                    closeQuietly(opened)   // close() was called while connecting
                }
            }
            readLoop(opened, mySession, events)
        }
    }

    override fun send(line: String): Boolean {
        val current = socket ?: return false
        writer.execute {
            try {
                current.outputStream.write((line + "\n").toByteArray(Charsets.US_ASCII))
                current.outputStream.flush()
            } catch (e: IOException) {
                closeQuietly(current)   // ends the read loop, which reports the disconnect
            }
        }
        return true
    }

    override fun close() {
        session++
        socket?.let(::closeQuietly)
        socket = null
    }

    override fun shutdown() {
        close()
        writer.shutdown()
    }

    private fun openSocket(device: BluetoothDevice): BluetoothSocket {
        val uuid = UUID.fromString(Protocol.SPP_UUID)
        // The standard way first (the one Serial Bluetooth Terminal uses), then
        // the insecure variant that some modules need.
        val attempts: List<Pair<String, () -> BluetoothSocket>> = listOf(
            "secure SPP" to { device.createRfcommSocketToServiceRecord(uuid) },
            "insecure SPP" to { device.createInsecureRfcommSocketToServiceRecord(uuid) },
        )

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
                // Any exception (also SecurityException) goes into the report.
                candidate?.let(::closeQuietly)
                report.append("$label: ${e.javaClass.simpleName}: ${e.message}\n")
            }
        }
        throw ConnectFailedException(report.toString().trim())
    }

    private fun readLoop(current: BluetoothSocket, mySession: Int, events: TransportEvents) {
        val assembler = LineAssembler()
        val buffer = ByteArray(READ_BUFFER_SIZE)
        try {
            val input = current.inputStream
            while (true) {
                val count = input.read(buffer)
                if (count < 0) break
                for (line in assembler.feed(buffer, count)) {
                    post(mySession) { events.onLine(line) }
                }
            }
        } catch (e: IOException) {
            // Link lost or closed: report it below.
        } finally {
            closeQuietly(current)
            post(mySession) {
                socket = null
                events.onDisconnected()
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
            // The socket is unusable either way.
        }
    }

    private class ConnectFailedException(report: String) : IOException(report)

    private companion object {
        const val READ_BUFFER_SIZE = 256
        const val RETRY_PAUSE_MS = 300L
    }
}
