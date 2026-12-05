/*******************************************************************************
 * File   : DoorLog.kt
 * Layer  : Android app / data
 * Author : Omar Ahmed
 * Brief  : Door log (REQ-DOR-03, REQ-APP-05): one entry per door change,
 *          stamped with the phone's clock, kept in a small text file so the
 *          log survives closing the app. Also decides which DOOR: lines are
 *          real changes (uart_protocol.md Section 8.7).
 ******************************************************************************/
package com.cse322.homecontrol.data

import java.io.File
import java.io.IOException

data class DoorEvent(val timeMillis: Long, val open: Boolean)

/**
 * The STATUS? reply uses the same DOOR: format as a real change, so a DOOR:
 * line is logged only when it differs from the last state the app knows.
 * The first state after connecting only sets the label.
 */
class DoorChangeFilter {
    private var known: Boolean? = null

    /** Call on every new connection. */
    fun reset() {
        known = null
    }

    /** Returns true when this report is a change that must be logged. */
    fun isChange(open: Boolean): Boolean {
        val previous = known
        known = open
        return previous != null && previous != open
    }
}

/** Stores the log as lines "<millis>,OPEN" or "<millis>,CLOSED", oldest first. */
class DoorLogStore(private val file: File) {

    /** Reads the saved log. Damaged lines are skipped, a missing file is empty. */
    fun load(): List<DoorEvent> = try {
        if (file.exists()) file.readLines().mapNotNull(::decode) else emptyList()
    } catch (e: IOException) {
        emptyList()
    }

    /** Appends one entry. Returns false if the file could not be written. */
    fun append(event: DoorEvent): Boolean = try {
        file.appendText(encode(event) + "\n")
        true
    } catch (e: IOException) {
        false
    }

    companion object {
        fun encode(event: DoorEvent): String =
            "${event.timeMillis},${if (event.open) "OPEN" else "CLOSED"}"

        fun decode(line: String): DoorEvent? {
            val parts = line.trim().split(',')
            if (parts.size != 2) return null
            val time = parts[0].toLongOrNull() ?: return null
            return when (parts[1]) {
                "OPEN" -> DoorEvent(time, open = true)
                "CLOSED" -> DoorEvent(time, open = false)
                else -> null
            }
        }
    }
}
