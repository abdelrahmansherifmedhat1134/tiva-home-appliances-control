/*******************************************************************************
 * File   : DoorLogAdapter.kt
 * Layer  : Android app / screen
 * Author : Omar Ahmed
 * Brief  : Shows the door log (REQ-APP-05) as a list: phone date and time,
 *          then "Opened" or "Closed".
 ******************************************************************************/
package com.cse322.homecontrol

import android.view.LayoutInflater
import android.view.ViewGroup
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
        holder.binding.logTime.text = timeFormat.format(Date(entry.timeMillis))
        holder.binding.logEvent.setText(if (entry.open) R.string.log_opened else R.string.log_closed)
    }

    override fun getItemCount(): Int = entries.size
}
