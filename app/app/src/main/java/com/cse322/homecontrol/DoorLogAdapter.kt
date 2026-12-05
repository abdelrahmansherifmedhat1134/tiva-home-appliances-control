/*******************************************************************************
 * File   : DoorLogAdapter.kt
 * Layer  : Android app / screen
 * Author : Omar Ahmed
 * Brief  : Shows the door log (REQ-APP-05) as a timeline, newest first:
 *          "Opened" or "Closed", then the phone's date and time.
 ******************************************************************************/
package com.cse322.homecontrol

import android.content.res.ColorStateList
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import androidx.core.content.ContextCompat
import androidx.recyclerview.widget.RecyclerView
import com.cse322.homecontrol.data.DoorEvent
import com.cse322.homecontrol.databinding.ItemDoorLogBinding
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class DoorLogAdapter : RecyclerView.Adapter<DoorLogAdapter.Holder>() {

    private var entries: List<DoorEvent> = emptyList()
    private val timeFormat = SimpleDateFormat("EEE dd MMM yyyy, HH:mm:ss", Locale.getDefault())

    class Holder(val binding: ItemDoorLogBinding) : RecyclerView.ViewHolder(binding.root)

    /** The log is short and only grows by one entry, so a full refresh is fine. */
    @android.annotation.SuppressLint("NotifyDataSetChanged")
    fun submit(newEntries: List<DoorEvent>) {
        entries = newEntries
        notifyDataSetChanged()
    }

    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): Holder =
        Holder(ItemDoorLogBinding.inflate(LayoutInflater.from(parent.context), parent, false))

    override fun onBindViewHolder(holder: Holder, position: Int) {
        val entry = entries[position]
        val context = holder.binding.root.context
        holder.binding.logEvent.setText(if (entry.open) R.string.log_opened else R.string.log_closed)
        holder.binding.logTime.text = timeFormat.format(Date(entry.timeMillis))

        // Opened entries get the warm dot, closed ones the quiet grey.
        val dotColor = if (entry.open) R.color.bulb_on else R.color.ink_muted
        holder.binding.logDot.backgroundTintList = ColorStateList.valueOf(ContextCompat.getColor(context, dotColor))
        holder.binding.logRail.visibility = if (position == entries.lastIndex) View.INVISIBLE else View.VISIBLE
    }

    override fun getItemCount(): Int = entries.size
}
