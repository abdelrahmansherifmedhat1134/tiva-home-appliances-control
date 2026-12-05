/*******************************************************************************
 * File   : ProtocolTest.kt
 * Layer  : Android app / unit tests
 * Author : Omar Ahmed
 * Brief  : Checks Protocol, LineAssembler and the door-log rules against the
 *          formats and examples of docs/uart_protocol.md. Plain JUnit, runs
 *          on the PC without a phone (Android Studio: right-click > Run).
 ******************************************************************************/
package com.cse322.homecontrol.protocol

import com.cse322.homecontrol.data.DoorChangeFilter
import com.cse322.homecontrol.data.DoorEvent
import com.cse322.homecontrol.data.DoorLogStore
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ProtocolTest {

    // ---- commands the app sends (Section 2.1) -------------------------------

    @Test
    fun commandLines() {
        assertEquals("LAMP:1", Command.Lamp(true).line)
        assertEquals("LAMP:0", Command.Lamp(false).line)
        assertEquals("PLUG:1", Command.Plug(true).line)
        assertEquals("PLUG:0", Command.Plug(false).line)
        assertEquals("LIMIT:30", Command.Limit(30).line)
        assertEquals("LIMIT:-5", Command.Limit(-5).line)
        assertEquals("STATUS?", Command.Status.line)
    }

    // ---- board lines (Section 2.2, 2.3) -------------------------------------

    @Test
    fun temperature() {
        assertEquals(BoardMessage.Temperature("27.5", 275), Protocol.parseBoardLine("TEMP:27.5"))
        assertEquals(BoardMessage.Temperature("9.0", 90), Protocol.parseBoardLine("TEMP:9.0"))
        assertEquals(BoardMessage.Temperature("-0.4", -4), Protocol.parseBoardLine("TEMP:-0.4"))
        assertEquals(BoardMessage.Temperature("0.0", 0), Protocol.parseBoardLine("TEMP:0.0"))
    }

    @Test
    fun temperatureRejectsBadFormats() {
        for (bad in listOf("TEMP:27", "TEMP:27.55", "TEMP:027.5", "TEMP:abc", "TEMP:", "TEMP:+1.0", "TEMP:.5")) {
            assertNull(bad, Protocol.parseBoardLine(bad))
        }
    }

    @Test
    fun doorAlarmAndStatusLines() {
        assertEquals(BoardMessage.Door(true), Protocol.parseBoardLine("DOOR:OPEN"))
        assertEquals(BoardMessage.Door(false), Protocol.parseBoardLine("DOOR:CLOSED"))
        assertEquals(BoardMessage.Alarm(true), Protocol.parseBoardLine("ALARM:1"))
        assertEquals(BoardMessage.Alarm(false), Protocol.parseBoardLine("ALARM:0"))
        assertEquals(BoardMessage.Lamp(true), Protocol.parseBoardLine("LAMP:1"))
        assertEquals(BoardMessage.Plug(false), Protocol.parseBoardLine("PLUG:0"))
    }

    @Test
    fun acks() {
        assertEquals(BoardMessage.Ack(Command.Lamp(true)), Protocol.parseBoardLine("ACK:LAMP:1"))
        assertEquals(BoardMessage.Ack(Command.Plug(false)), Protocol.parseBoardLine("ACK:PLUG:0"))
        assertEquals(BoardMessage.Ack(Command.Limit(25)), Protocol.parseBoardLine("ACK:LIMIT:25"))
        assertNull(Protocol.parseBoardLine("ACK:LAMP:2"))
        assertNull(Protocol.parseBoardLine("ACK:"))
    }

    @Test
    fun unknownLinesAreIgnored() {
        for (bad in listOf("", "HELLO", ":1", "door:open", "DOOR:open", "ALARM:2", "LAMP: 1", "TEMP 27.5")) {
            assertNull(bad, Protocol.parseBoardLine(bad))
        }
    }

    // ---- limit values (Section 3) -------------------------------------------

    @Test
    fun limitRange() {
        assertEquals(30, Protocol.parseLimit("30"))
        assertEquals(-10, Protocol.parseLimit("-10"))
        assertEquals(32767, Protocol.parseLimit("32767"))
        assertEquals(-32768, Protocol.parseLimit("-32768"))
        for (bad in listOf("32768", "-32769", "40000", "abc", "", "+5", "1.5", "123456", " 30")) {
            assertNull(bad, Protocol.parseLimit(bad))
        }
    }

    // ---- line assembly (Section 8.3) ----------------------------------------

    @Test
    fun linesSplitAcrossReads() {
        val assembler = LineAssembler()
        assertEquals(emptyList<String>(), assembler.feed("TEM".toByteArray()))
        assertEquals(listOf("TEMP:26.3"), assembler.feed("P:26.3\nDO".toByteArray()))
        assertEquals(listOf("DOOR:OPEN"), assembler.feed("OR:OPEN\n".toByteArray()))
    }

    @Test
    fun crIsDroppedAndEmptyLinesSkipped() {
        val assembler = LineAssembler()
        assertEquals(listOf("ACK:LAMP:1", "ALARM:0"), assembler.feed("ACK:LAMP:1\r\n\n\r\nALARM:0\n".toByteArray()))
    }

    @Test
    fun countLimitsTheBytesRead() {
        val assembler = LineAssembler()
        val buffer = "ALARM:1\nGARBAGE".toByteArray()
        assertEquals(listOf("ALARM:1"), assembler.feed(buffer, 8))
    }

    @Test
    fun tooLongLineIsDiscardedThenResyncs() {
        val assembler = LineAssembler(maxLineLength = 10)
        val input = "X".repeat(40) + "\nTEMP:1.0\n"
        assertEquals(listOf("TEMP:1.0"), assembler.feed(input.toByteArray()))
    }

    // ---- door log rules (Section 8.7) ---------------------------------------

    @Test
    fun firstDoorStateAfterConnectIsNotLogged() {
        val filter = DoorChangeFilter()
        assertFalse(filter.isChange(false))   // STATUS? reply: label only
        assertTrue(filter.isChange(true))     // real change
        assertFalse(filter.isChange(true))    // same state again
        assertTrue(filter.isChange(false))
        filter.reset()                        // reconnect
        assertFalse(filter.isChange(true))
    }

    @Test
    fun doorLogEncoding() {
        val event = DoorEvent(1765000000000L, open = true)
        assertEquals("1765000000000,OPEN", DoorLogStore.encode(event))
        assertEquals(event, DoorLogStore.decode("1765000000000,OPEN"))
        assertEquals(DoorEvent(5L, open = false), DoorLogStore.decode("5,CLOSED"))
        assertNull(DoorLogStore.decode("garbage"))
        assertNull(DoorLogStore.decode("x,OPEN"))
        assertNull(DoorLogStore.decode("5,AJAR"))
    }

    @Test
    fun doorLogFileRoundTrip() {
        val file = java.io.File.createTempFile("door_log", ".txt")
        try {
            file.delete()
            val store = DoorLogStore(file)
            assertEquals(emptyList<DoorEvent>(), store.load())
            assertTrue(store.append(DoorEvent(1L, open = true)))
            assertTrue(store.append(DoorEvent(2L, open = false)))
            assertEquals(listOf(DoorEvent(1L, true), DoorEvent(2L, false)), store.load())
        } finally {
            file.delete()
        }
    }
}
