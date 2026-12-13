# Railway 2.0 release checklist

Local build, 13 December 2026. See [launch instructions](../README.md#testing-railway-20-locally), [packet layouts](../SPEC.md) and [test history](../STATUS.md). The previous eight-byte telemetry packet remains compatible. New features require the matching firmware and controller.

| Area | Implemented | Check during ordinary use |
|---|---|---|
| Drive | Coast exits Autopilot, caps apply each tick, STOP takes priority, stale preferences preserve journey state. | Lower the cap mid-leg. Coast at a station and confirm no departure. Check STOP during music. |
| Connection | Live drive stays separate from the throttle target. Bounded automatic reconnect, telemetry age, wake lock cleanup and firmware diagnostics. | Reconnect while Autopilot is active. Check the observed drive and take control deliberately. |
| Audio | Onboard catalog and queue, saved playlists, shuffle, repeat modes, artwork, duration, approximate progress, music fades and acceleration-sensitive chug. | Play a saved queue. Try Next, Stop, a whistle over music and the natural end of a queue. |
| Controller | Installable shell, favicon, maskable icons, offline cache, optional haptics, daylight and a second STOP when the main button scrolls away. | Check phone layout, installation and offline launch after one successful online load. |
| Battery | Existing voltage compensation, fault behavior and switch logic retained. Added filtered history, sustained idle warning and qualified runtime range. | Observe normal use. No calibration runs or deliberate discharge. No automatic throttle changes. |
| Journeys | Five presets, phase display, timers, configurable pauses and opt-in station reversal. | Start with Classic. Confirm elapsed time, bell and dwell. Reversal remains off unless selected. |
| Idle | After 15 minutes disconnected, stopped and silent without Autopilot, wait for an OFF/ON cycle. | Use the switch normally. No dedicated sleep test needed. |

## Validation and limits

- Native tests exercise caps 20–100, journey expiry and reversal across all presets, simulated supply dips, faults, queue validation, sequencing and music fades. The diagnostic tests use simulated devices.
- Web tests cover protocol packing, battery trends, older peripherals, live-state adoption, queue writes, delayed commands, STOP and offline reload. CI runs the native, web and ESP-IDF builds separately from physical devices. The hosted workflow has not run locally.
- The onboard catalog is generated from installed files at mount. Artwork uses original winter motifs. Source recordings contain no reliable artist tags. Named playlists stay on the browser. Keep Running or Autopilot is required for playback after disconnect.
- Music keeps the 1.5-second gap between songs. Fades address digital transitions. Empty-buffer and clipping counters help distinguish playback problems from the reported analog floor. No hardware fix or fully gapless decoder is claimed.
- Settings shows recent history for one connection. Reconnecting starts a fresh chart. The protected Japcell 103040 1200 mAh pack has voltage sensing only. Filtered history cannot measure actual current or guarantee runtime.
- Simulated voltage dips do not establish radio stability or prevent physical brownouts. Test results on the actual train belong in [STATUS](../STATUS.md).
