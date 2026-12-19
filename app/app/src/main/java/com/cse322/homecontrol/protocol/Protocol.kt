/*******************************************************************************
 * File   : Protocol.kt
 * Layer  : Android app / protocol
 * Author : Omar Ahmed
 * Brief  : Message formats of docs/uart_protocol.md. Turns one line from the
 *          board into a BoardMessage and builds the command lines the app
 *          sends. Pure Kotlin (no Android classes), covered by JUnit tests.
 ******************************************************************************/
package com.cse322.homecontrol.protocol

/** A line the board sends (uart_protocol.md Section 2.2 and 2.3). */
sealed interface BoardMessage {
    /** TEMP:<t>. [text] is the value exactly as sent, [tenths] is t x 10. */
    data class Temperature(val text: String, val tenths: Int) : BoardMessage
    data class Door(val open: Boolean) : BoardMessage
    data class Alarm(val active: Boolean) : BoardMessage

    /**
     * LAMP:x and PLUG:x come in the STATUS? reply (relay state). LAMP:x also
     * comes alone when the wall switch toggles the lamp (lamp XOR, decision 47).
     */
    data class Lamp(val on: Boolean) : BoardMessage
    data class Plug(val on: Boolean) : BoardMessage

    /** ACK:<command>, the command the board accepted. */
    data class Ack(val command: Command) : BoardMessage
}

/** A line the app sends (uart_protocol.md Section 2.1), without the newline. */
sealed interface Command {
    val line: String

    data class Lamp(val on: Boolean) : Command {
        override val line: String get() = "LAMP:${bit(on)}"
    }

    data class Plug(val on: Boolean) : Command {
        override val line: String get() = "PLUG:${bit(on)}"
    }

    data class Limit(val celsius: Int) : Command {
        override val line: String get() = "LIMIT:$celsius"
    }

    data object Status : Command {
        override val line: String get() = "STATUS?"
    }
}

private fun bit(on: Boolean): String = if (on) "1" else "0"

object Protocol {
    /** Bluetooth serial port profile UUID used by the HC-05 (Section 8.1). */
    const val SPP_UUID = "00001101-0000-1000-8000-00805F9B34FB"

    /** The board's limit before the first LIMIT: (Section 3). */
    const val DEFAULT_LIMIT = 30

    /** The board accepts limits that fit a signed 16-bit value (Section 3). */
    const val LIMIT_MIN = -32768
    const val LIMIT_MAX = 32767

    private val TEMP_FORMAT = Regex("""-?(0|[1-9][0-9]*)\.[0-9]""")
    private val LIMIT_FORMAT = Regex("""-?[0-9]{1,5}""")

    /** Parses one line from the board. Unknown or malformed lines give null. */
    fun parseBoardLine(line: String): BoardMessage? {
        val separator = line.indexOf(':')
        if (separator <= 0) return null
        val key = line.substring(0, separator)
        val value = line.substring(separator + 1)

        return when (key) {
            "TEMP" -> parseTemperature(value)
            "DOOR" -> when (value) {
                "OPEN" -> BoardMessage.Door(open = true)
                "CLOSED" -> BoardMessage.Door(open = false)
                else -> null
            }
            "ALARM" -> parseBit(value)?.let { BoardMessage.Alarm(it) }
            "LAMP" -> parseBit(value)?.let { BoardMessage.Lamp(it) }
            "PLUG" -> parseBit(value)?.let { BoardMessage.Plug(it) }
            "ACK" -> parseCommand(value)?.let { BoardMessage.Ack(it) }
            else -> null
        }
    }

    /** Parses a command line such as "LAMP:1" (used for the text after ACK:). */
    fun parseCommand(line: String): Command? {
        if (line == Command.Status.line) return Command.Status
        val separator = line.indexOf(':')
        if (separator <= 0) return null
        val value = line.substring(separator + 1)

        return when (line.substring(0, separator)) {
            "LAMP" -> parseBit(value)?.let { Command.Lamp(it) }
            "PLUG" -> parseBit(value)?.let { Command.Plug(it) }
            "LIMIT" -> parseLimit(value)?.let { Command.Limit(it) }
            else -> null
        }
    }

    /**
     * Checks a limit typed by the user or received in an ACK: optional "-",
     * 1 to 5 digits, inside the s16 range. Returns null when it is invalid.
     */
    fun parseLimit(text: String): Int? {
        if (!LIMIT_FORMAT.matches(text)) return null
        val value = text.toIntOrNull() ?: return null
        return if (value in LIMIT_MIN..LIMIT_MAX) value else null
    }

    private fun parseBit(value: String): Boolean? = when (value) {
        "1" -> true
        "0" -> false
        else -> null
    }

    private fun parseTemperature(value: String): BoardMessage.Temperature? {
        if (!TEMP_FORMAT.matches(value)) return null
        val negative = value.startsWith('-')
        val digits = value.removePrefix("-").replace(".", "").toIntOrNull() ?: return null
        return BoardMessage.Temperature(value, if (negative) -digits else digits)
    }
}
