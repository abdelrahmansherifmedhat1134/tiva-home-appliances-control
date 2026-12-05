/*******************************************************************************
 * File   : BleSerialTransport.kt
 * Layer  : Android app / bluetooth
 * Author : Omar Ahmed
 * Brief  : Serial link over Bluetooth Low Energy, for BLE modules sold as
 *          "HC-05" (HM-10, BT05, AT-09, JDY clones) and similar. BLE has no
 *          standard serial profile: the module exposes a vendor service with
 *          a characteristic the phone writes to and one it gets notified on.
 *          The service list and the connect sequence follow Kai Morich's
 *          SimpleBluetoothLeTerminal (MIT licence), the open-source core of
 *          the Serial Bluetooth Terminal app:
 *          connect GATT -> discover services -> pick the serial
 *          characteristics -> request a larger MTU -> enable notifications.
 ******************************************************************************/
package com.cse322.homecontrol.bluetooth

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothGattService
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import com.cse322.homecontrol.protocol.LineAssembler
import java.util.UUID

@SuppressLint("MissingPermission") // the screen checks BLUETOOTH_CONNECT before connecting
internal class BleSerialTransport(context: Context) : Transport {

    override val name = "BLE"

    private val appContext = context.applicationContext
    private val mainHandler = Handler(Looper.getMainLooper())
    private val assembler = LineAssembler()

    /** Same idea as in ClassicSppTransport: callbacks of an old session are dropped. */
    private var session = 0

    private var events: TransportEvents? = null
    private var device: BluetoothDevice? = null
    private var gatt: BluetoothGatt? = null
    private var readChar: BluetoothGattCharacteristic? = null
    private var writeChar: BluetoothGattCharacteristic? = null
    private var connected = false
    private var gattErrorRetried = false

    /** Bytes per write: MTU - 3. 20 until the module agrees to a larger MTU. */
    private var payloadSize = DEFAULT_MTU - 3
    private val writeQueue = ArrayDeque<ByteArray>()
    private var writePending = false

    private val connectTimeout = Runnable { fail("no answer from the module within ${CONNECT_TIMEOUT_MS / 1000} s") }

    // ---- Transport ----------------------------------------------------------

    override fun connect(device: BluetoothDevice, events: TransportEvents) {
        close()
        this.events = events
        this.device = device
        gattErrorRetried = false
        mainHandler.postDelayed(connectTimeout, CONNECT_TIMEOUT_MS)
        openGatt()
    }

    override fun send(line: String): Boolean {
        if (!connected) return false
        val bytes = (line + "\n").toByteArray(Charsets.US_ASCII)
        var from = 0
        while (from < bytes.size) {
            val to = minOf(from + payloadSize, bytes.size)
            writeQueue.addLast(bytes.copyOfRange(from, to))
            from = to
        }
        if (!writePending) writeNext()
        return true
    }

    override fun close() {
        session++
        releaseGatt()
        events = null
        device = null
    }

    override fun shutdown() = close()

    // ---- connect sequence (main thread) -------------------------------------

    private fun openGatt() {
        val target = device ?: return
        val callback = Callback(session)
        val opened = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            target.connectGatt(appContext, false, callback, BluetoothDevice.TRANSPORT_LE)
        } else {
            target.connectGatt(appContext, false, callback)
        }
        if (opened == null) fail("connectGatt failed") else gatt = opened
        // continues in onConnectionStateChange
    }

    private fun onConnectionStateChange(status: Int, newState: Int) {
        val current = gatt ?: return
        when (newState) {
            BluetoothProfile.STATE_CONNECTED ->
                if (!current.discoverServices()) fail("discoverServices failed")
            BluetoothProfile.STATE_DISCONNECTED -> when {
                connected -> lostLink()
                // GATT error 133 right after connectGatt is common on some phones
                // (Xiaomi among them) and usually clears on a second try.
                status == GATT_ERROR && !gattErrorRetried -> {
                    gattErrorRetried = true
                    releaseGattOnly()
                    mainHandler.postDelayed({ if (device != null) openGatt() }, GATT_RETRY_DELAY_MS)
                }
                else -> fail("GATT status $status")
            }
        }
    }

    private fun onServicesDiscovered(status: Int) {
        val current = gatt ?: return
        if (status != BluetoothGatt.GATT_SUCCESS) {
            fail("service discovery failed, status $status")
            return
        }
        if (!pickSerialCharacteristics(current.services)) {
            fail("no serial service found. Services: " + current.services.joinToString { it.uuid.toString() })
            return
        }
        // A larger MTU lets a whole line go in one write. If the request is
        // refused, carry on with the default 20-byte writes.
        if (!current.requestMtu(MAX_MTU)) enableNotifications()
        // continues in onMtuChanged
    }

    private fun onMtuChanged(mtu: Int, status: Int) {
        if (status == BluetoothGatt.GATT_SUCCESS) payloadSize = mtu - 3
        enableNotifications()
    }

    private fun enableNotifications() {
        val current = gatt ?: return
        val read = readChar ?: return
        val write = writeChar ?: return

        if (write.properties and (WRITE or WRITE_NO_RESPONSE) == 0) {
            fail("write characteristic not writable")
            return
        }
        if (!current.setCharacteristicNotification(read, true)) {
            fail("no notification for read characteristic")
            return
        }
        val cccd = read.getDescriptor(CCCD)
        if (cccd == null) {
            // Some clones notify without a configuration descriptor.
            onReady()
            return
        }
        val value = when {
            read.properties and BluetoothGattCharacteristic.PROPERTY_INDICATE != 0 ->
                BluetoothGattDescriptor.ENABLE_INDICATION_VALUE
            read.properties and BluetoothGattCharacteristic.PROPERTY_NOTIFY != 0 ->
                BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
            else -> {
                fail("read characteristic cannot notify")
                return
            }
        }
        if (!writeDescriptor(current, cccd, value)) fail("could not enable notifications")
        // continues in onDescriptorWrite
    }

    private fun onDescriptorWrite(descriptor: BluetoothGattDescriptor, status: Int) {
        if (descriptor.characteristic != readChar || connected) return
        if (status == BluetoothGatt.GATT_SUCCESS) onReady() else fail("enable notifications failed, status $status")
    }

    private fun onReady() {
        mainHandler.removeCallbacks(connectTimeout)
        connected = true
        events?.onConnected()
    }

    /**
     * Finds the module's serial characteristics: first by the known vendor
     * services (the same list as Serial Bluetooth Terminal), then any
     * characteristic pair that can notify and be written.
     */
    private fun pickSerialCharacteristics(services: List<BluetoothGattService>): Boolean {
        for (service in services) {
            when (service.uuid) {
                CC254X_SERVICE -> {   // HM-10 and most "HC-05 BLE" / BT05 / AT-09 clones
                    val rw = service.getCharacteristic(CC254X_CHAR_RW)
                    val w = service.getCharacteristic(CC254X_CHAR_W)?.takeIf { it.isWritable() }
                    readChar = rw
                    writeChar = w ?: rw
                }
                NRF_SERVICE -> {      // Nordic UART service
                    val c2 = service.getCharacteristic(NRF_CHAR_2)
                    val c3 = service.getCharacteristic(NRF_CHAR_3)
                    if (c2 != null && c3 != null) {
                        if (c2.isWritable()) {
                            writeChar = c2; readChar = c3
                        } else {
                            writeChar = c3; readChar = c2
                        }
                    }
                }
                MICROCHIP_SERVICE -> { // Microchip RN4870 / BM70
                    readChar = service.getCharacteristic(MICROCHIP_CHAR_RW)
                    writeChar = service.getCharacteristic(MICROCHIP_CHAR_W) ?: readChar
                }
            }
            if (readChar != null && writeChar != null) return true
        }

        // Unknown vendor service: take a characteristic that notifies and one
        // that is writable, preferring a single characteristic that does both.
        for (service in services) {
            if (service.uuid in STANDARD_SERVICES) continue
            val notifying = service.characteristics.filter { it.canNotify() }
            val both = notifying.firstOrNull { it.isWritable() }
            val read = both ?: notifying.firstOrNull()
            val write = both ?: service.characteristics.firstOrNull { it.isWritable() }
            if (read != null && write != null) {
                readChar = read
                writeChar = write
                return true
            }
        }
        return false
    }

    // ---- data (main thread) -------------------------------------------------

    private fun onData(data: ByteArray) {
        for (line in assembler.feed(data)) events?.onLine(line)
    }

    private fun writeNext() {
        val current = gatt
        val write = writeChar
        val chunk = writeQueue.removeFirstOrNull()
        if (current == null || write == null || chunk == null) {
            writePending = false
            return
        }
        writePending = true
        if (!writeCharacteristic(current, write, chunk)) lostLink()
        // continues in onCharacteristicWrite
    }

    private fun onCharacteristicWrite(status: Int) {
        if (!connected) return
        if (status != BluetoothGatt.GATT_SUCCESS) lostLink() else writeNext()
    }

    // ---- endings ------------------------------------------------------------

    private fun fail(reason: String) {
        val listener = events
        session++
        releaseGatt()
        events = null
        device = null
        listener?.onConnectFailed("$name: $reason")
    }

    private fun lostLink() {
        val listener = events
        session++
        releaseGatt()
        events = null
        device = null
        listener?.onDisconnected()
    }

    private fun releaseGatt() {
        mainHandler.removeCallbacks(connectTimeout)
        releaseGattOnly()
        connected = false
        readChar = null
        writeChar = null
        writeQueue.clear()
        writePending = false
        payloadSize = DEFAULT_MTU - 3
        assembler.reset()
    }

    private fun releaseGattOnly() {
        gatt?.let {
            it.disconnect()
            it.close()
        }
        gatt = null
    }

    // ---- Android API differences --------------------------------------------

    /** Android 13 added value-passing write calls; older versions set the value first. */
    private fun writeCharacteristic(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray): Boolean =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            g.writeCharacteristic(c, value, c.writeType) == BluetoothStatusCodes.SUCCESS
        } else {
            @Suppress("DEPRECATION")
            c.value = value
            @Suppress("DEPRECATION")
            g.writeCharacteristic(c)
        }

    private fun writeDescriptor(g: BluetoothGatt, d: BluetoothGattDescriptor, value: ByteArray): Boolean =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            g.writeDescriptor(d, value) == BluetoothStatusCodes.SUCCESS
        } else {
            @Suppress("DEPRECATION")
            d.value = value
            @Suppress("DEPRECATION")
            g.writeDescriptor(d)
        }

    private fun BluetoothGattCharacteristic.isWritable() = properties and (WRITE or WRITE_NO_RESPONSE) != 0

    private fun BluetoothGattCharacteristic.canNotify() =
        properties and (BluetoothGattCharacteristic.PROPERTY_NOTIFY or BluetoothGattCharacteristic.PROPERTY_INDICATE) != 0

    /**
     * GATT callbacks arrive on a Binder thread. Each one is moved to the main
     * thread and dropped if its session has ended.
     */
    private inner class Callback(private val mySession: Int) : BluetoothGattCallback() {

        private fun onMain(block: () -> Unit) {
            mainHandler.post { if (mySession == session) block() }
        }

        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) =
            onMain { this@BleSerialTransport.onConnectionStateChange(status, newState) }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) =
            onMain { this@BleSerialTransport.onServicesDiscovered(status) }

        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) =
            onMain { this@BleSerialTransport.onMtuChanged(mtu, status) }

        override fun onDescriptorWrite(g: BluetoothGatt, descriptor: BluetoothGattDescriptor, status: Int) =
            onMain { this@BleSerialTransport.onDescriptorWrite(descriptor, status) }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) =
            onMain { this@BleSerialTransport.onCharacteristicWrite(status) }

        /** Android 13 and newer: the value comes as a parameter. */
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray) {
            val copy = value.copyOf()
            onMain { if (c == readChar) onData(copy) }
        }

        /** Android 12 and older: the value is read from the characteristic. */
        @Deprecated("Replaced on Android 13 by the overload with a value parameter")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) return
            @Suppress("DEPRECATION")
            val copy = c.value?.copyOf() ?: return   // copy now: the value changes with the next packet
            onMain { if (c == readChar) onData(copy) }
        }
    }

    private companion object {
        const val DEFAULT_MTU = 23
        const val MAX_MTU = 512
        const val GATT_ERROR = 133
        const val CONNECT_TIMEOUT_MS = 20_000L
        const val GATT_RETRY_DELAY_MS = 500L
        const val WRITE = BluetoothGattCharacteristic.PROPERTY_WRITE
        const val WRITE_NO_RESPONSE = BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE

        val CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
        val CC254X_SERVICE: UUID = UUID.fromString("0000ffe0-0000-1000-8000-00805f9b34fb")
        val CC254X_CHAR_RW: UUID = UUID.fromString("0000ffe1-0000-1000-8000-00805f9b34fb")
        val CC254X_CHAR_W: UUID = UUID.fromString("0000ffe2-0000-1000-8000-00805f9b34fb")
        val NRF_SERVICE: UUID = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e")
        val NRF_CHAR_2: UUID = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e")
        val NRF_CHAR_3: UUID = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e")
        val MICROCHIP_SERVICE: UUID = UUID.fromString("49535343-fe7d-4ae5-8fa9-9fafd205e455")
        val MICROCHIP_CHAR_RW: UUID = UUID.fromString("49535343-1e4d-4bd9-ba61-23c647249616")
        val MICROCHIP_CHAR_W: UUID = UUID.fromString("49535343-8841-43f4-a8d4-ecbe34729bb3")

        /** Generic access, generic attribute, device information, battery. */
        val STANDARD_SERVICES: Set<UUID> = setOf(
            UUID.fromString("00001800-0000-1000-8000-00805f9b34fb"),
            UUID.fromString("00001801-0000-1000-8000-00805f9b34fb"),
            UUID.fromString("0000180a-0000-1000-8000-00805f9b34fb"),
            UUID.fromString("0000180f-0000-1000-8000-00805f9b34fb"),
        )
    }
}
