/*******************************************************************************
 * File   : AlarmSound.kt
 * Layer  : Android app / screen helper
 * Author : Omar Ahmed
 * Brief  : Loud, high-pitched alarm tone for REQ-LIM-03. It plays on the
 *          phone's ALARM audio stream (the alarm-clock volume, which rings
 *          even when the ringer is silent) at full tone level, and repeats
 *          until stop() is called: when the user taps "Silence", when the
 *          board sends ALARM:0, or when the screen is closed.
 ******************************************************************************/
package com.cse322.homecontrol

import android.media.AudioManager
import android.media.ToneGenerator

class AlarmSound {

    private var tone: ToneGenerator? = null

    val isPlaying: Boolean
        get() = tone != null

    /** Starts the repeating alarm tone; does nothing if it is already playing. */
    fun start() {
        if (tone != null) return
        tone = try {
            ToneGenerator(AudioManager.STREAM_ALARM, ToneGenerator.MAX_VOLUME).also {
                // High two-tone siren; with no duration it repeats until stopTone().
                it.startTone(ToneGenerator.TONE_CDMA_EMERGENCY_RINGBACK)
            }
        } catch (e: RuntimeException) {
            // The phone could not open an audio stream: the dialog and banner still show.
            null
        }
    }

    /** Stops the tone and frees the audio stream. Safe to call at any time. */
    fun stop() {
        tone?.let {
            it.stopTone()
            it.release()
        }
        tone = null
    }
}
