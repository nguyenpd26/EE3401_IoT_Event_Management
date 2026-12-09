#include <iostream>
#include <iomanip>
#include <string>
#include "../include/Event.h"
#include "../include/SensorGenerator.h"
#include "../include/RingBuffer.h"
#include "../include/EventQueue.h"
#include "../include/HashTable.h"

// Helper function to map severity enum to string for console output
std::string severity_to_string(EventSeverity severity) {
    switch (severity) {
        case EventSeverity::INFO:     return "INFO    ";
        case EventSeverity::WARNING:  return "WARNING ";
        case EventSeverity::CRITICAL: return "CRITICAL";
        default:                      return "UNKNOWN ";
    }
}

// Helper function to print RingBuffer telemetry metrics
void print_telemetry_summary(const std::string& phase_title, const RingBuffer& rb) {
    std::cout << "\n========================================\n";
    std::cout << "  " << phase_title << "\n";
    std::cout << "========================================\n";
    std::cout << "Total Packets Received : " << rb.get_total_packets_received() << "\n";
    std::cout << "Dropped Packets        : " << rb.get_dropped_packets() << "\n";
    std::cout << "Overwritten Packets    : " << rb.get_overwritten_packets() << "\n";
    std::cout << "Total Lost Packets     : " << rb.get_lost_packets() << "\n";
    std::cout << "Peak Buffer Usage      : " << rb.get_peak_buffer_usage()
              << " / " << rb.get_capacity() << "\n";
    std::cout << "========================================\n\n";
}

int main() {
    std::cout << "[SYSTEM] Initializing IoT Event Management System...\n\n";

    SensorGenerator sensor_gen;
    EventQueue event_queue;
    HashTable state_registry;

    // =========================================================================
    // PHASE 1: STEADY-STATE 1-IN / 1-OUT PIPELINE (20 Iterations)
    // =========================================================================
    std::cout << ">>> PHASE 1: Steady-State Pipeline (Balanced Throughput) <<<\n";
    RingBuffer steady_buffer(16, OverflowPolicy::DropNew);

    for (int i = 1; i <= 20; ++i) {
        IoTEvent raw = sensor_gen.generate_random_event();
        if (steady_buffer.push(raw)) {
            IoTEvent buffered;
            if (steady_buffer.pop(buffered)) {
                event_queue.enqueue(buffered);
            }
        }

        IoTEvent active;
        while (event_queue.dequeue(active)) {
            state_registry.insert_or_update(active.device_id, active);
            std::cout << "[Iter " << std::setw(2) << i << "] Device: "
                      << std::setw(13) << std::left << active.device_id
                      << " | Val: " << std::fixed << std::setprecision(1) << active.sensor_val
                      << " | Sev: " << severity_to_string(active.severity) << "\n";
        }
    }
    print_telemetry_summary("PHASE 1 TELEMETRY (STEADY-STATE)", steady_buffer);

    // =========================================================================
    // PHASE 2: BURST OVERFLOW TEST — DropNew Policy (20 Pushes into 16 Slots)
    // =========================================================================
    std::cout << ">>> PHASE 2: Burst Overflow Test (Policy: DropNew) <<<\n";
    RingBuffer drop_new_buffer(16, OverflowPolicy::DropNew);

    for (int i = 1; i <= 20; ++i) {
        IoTEvent burst_ev = sensor_gen.generate_random_event();
        bool accepted = drop_new_buffer.push(burst_ev);
        std::cout << "[Burst " << std::setw(2) << i << "] Push -> "
                  << (accepted ? "ACCEPTED" : "DROPPED (Buffer Full)")
                  << " | Buffer Count: " << drop_new_buffer.get_count()
                  << "/" << drop_new_buffer.get_capacity() << "\n";
    }

    // Drain burst buffer into EventQueue -> HashTable
    IoTEvent drained_ev;
    while (drop_new_buffer.pop(drained_ev)) {
        event_queue.enqueue(drained_ev);
    }
    while (event_queue.dequeue(drained_ev)) {
        state_registry.insert_or_update(drained_ev.device_id, drained_ev);
    }
    print_telemetry_summary("PHASE 2 TELEMETRY (DropNew)", drop_new_buffer);

    // =========================================================================
    // PHASE 3: BURST OVERFLOW TEST — OverwriteOldest Policy (20 Pushes / 16 Slots)
    // =========================================================================
    std::cout << ">>> PHASE 3: Burst Overflow Test (Policy: OverwriteOldest) <<<\n";
    RingBuffer overwrite_buffer(16, OverflowPolicy::OverwriteOldest);

    for (int i = 1; i <= 20; ++i) {
        IoTEvent burst_ev = sensor_gen.generate_random_event();
        overwrite_buffer.push(burst_ev);
        std::cout << "[Burst " << std::setw(2) << i << "] Push -> "
                  << (i <= 16 ? "STORED" : "OVERWROTE OLDEST")
                  << " | Buffer Count: " << overwrite_buffer.get_count()
                  << "/" << overwrite_buffer.get_capacity() << "\n";
    }

    // Drain overwritten buffer into EventQueue -> HashTable
    while (overwrite_buffer.pop(drained_ev)) {
        event_queue.enqueue(drained_ev);
    }
    while (event_queue.dequeue(drained_ev)) {
        state_registry.insert_or_update(drained_ev.device_id, drained_ev);
    }
    print_telemetry_summary("PHASE 3 TELEMETRY (OverwriteOldest)", overwrite_buffer);

    // =========================================================================
    // FINAL REGISTRY QUERY & MEMORY LEAK VERIFICATION
    // =========================================================================
    IoTEvent latest_temp;
    if (state_registry.lookup("DEV_TEMP_001", latest_temp)) {
        std::cout << "[REGISTRY] Latest state for DEV_TEMP_001: "
                  << std::fixed << std::setprecision(1) << latest_temp.sensor_val
                  << "C (" << severity_to_string(latest_temp.severity) << ")\n";
    }

    if (steady_buffer.is_empty() &&
        drop_new_buffer.is_empty() &&
        overwrite_buffer.is_empty() &&
        event_queue.is_empty()) {
        std::cout << "[SYSTEM] Shutdown complete. All buffers drained, 0 leaked events.\n";
    }

    return 0;
}