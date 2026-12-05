/*******************************************************************************
 * File   : LineAssembler.kt
 * Layer  : Android app / protocol
 * Author : Omar Ahmed
 * Brief  : Collects bytes from the Bluetooth stream into complete lines.
 *          A line ends at '\n'; '\r' is dropped; empty lines are skipped.
 *          Bluetooth delivers data in arbitrary chunks, so a line can arrive
 *          split across reads (uart_protocol.md Section 8.3).
 ******************************************************************************/
package com.cse322.homecontrol.protocol

class LineAssembler(private val maxLineLength: Int = DEFAULT_MAX_LINE_LENGTH) {

    private val buffer = StringBuilder()

    /** True while skipping the rest of a line that was too long. */
    private var discarding = false

    /** Adds [count] bytes from [bytes] and returns the lines they completed. */
    fun feed(bytes: ByteArray, count: Int = bytes.size): List<String> {
        val lines = mutableListOf<String>()
        for (index in 0 until count) {
            val char = (bytes[index].toInt() and 0xFF).toChar()
            when {
                char == '\n' -> {
                    if (!discarding && buffer.isNotEmpty()) lines.add(buffer.toString())
                    buffer.setLength(0)
                    discarding = false
                }
                char == '\r' -> Unit
                discarding -> Unit
                buffer.length >= maxLineLength -> {
                    // Garbage or a lost newline: drop it and resync at the next '\n'.
                    buffer.setLength(0)
                    discarding = true
                }
                else -> buffer.append(char)
            }
        }
        return lines
    }

    /** Forgets any partial line, e.g. after a reconnect. */
    fun reset() {
        buffer.setLength(0)
        discarding = false
    }

    companion object {
        /** The longest valid board line is about 15 characters. */
        const val DEFAULT_MAX_LINE_LENGTH = 64
    }
}
