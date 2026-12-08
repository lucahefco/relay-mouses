#include <Arduino.h>


#include "HardwareConfig.h"
#include "src/proxy/button_state_merger.h"
#include "src/proxy/hid_mouse_normalizer.h"
#include "src/proxy/mmb_controller.h"
#include "src/proxy/mouse_accumulator.h"
#include "src/proxy/movement_engine.h"
#include "src/proxy/output_scheduler.h"
#include "src/proxy/physical_motion_override.h"
#include "src/proxy/profile_state.h"
#include "src/proxy/vision_lmb_engine.h"
#include "src/teensy/nonblocking_usb_mouse_sink.h"
#include "src/teensy/profile_storage.h"
#include "src/teensy/status_display.h"
#include "src/teensy/uart_receiver.h"

namespace {

proxy::MovementConfig makeMovementConfig() {
  proxy::MovementConfig config;
  config.dmr_hold_to_repeat = true;
  config.vertical_strength_multiplier =
      hardware_config::kVerticalStrengthMultiplier;
  config.horizontal_strength_multiplier =
      hardware_config::kHorizontalStrengthMultiplier;
  config.base_delay_ms = hardware_config::kBaseDelayMs;
  config.engine_enabled = hardware_config::kEnableMovementEngine;
  config.dmr_strength_multiplier = hardware_config::kDmrStrengthMultiplier;
  config.random_seed = hardware_config::kMovementRandomSeed;
  config.maximum_catchup_ms =
      hardware_config::kMovementMaximumCatchupMs;
  config.visual_assist.stale_after_ms =
      hardware_config::kLaptopUartStaleAfterMs;
  config.visual_assist.attack_duration_ms =
      hardware_config::kUartAttackDurationMs;
  config.visual_assist.release_duration_ms =
      hardware_config::kUartReleaseDurationMs;
  config.visual_assist.backlog_attack_duration_ms =
      hardware_config::kUartBacklogAttackDurationMs;
  config.visual_assist.maximum_measurement_hold_ms =
      hardware_config::kUartMaximumMeasurementHoldMs;
  config.visual_assist.minimum_confidence =
      hardware_config::kUartMinimumConfidence;
  config.visual_assist.counts_per_second_per_normalized_unit =
      hardware_config::kUartCountsPerSecondPerNormalizedUnit;
  config.visual_assist.maximum_counts_per_tick =
      hardware_config::kUartMaximumCountsPerTick;
  config.visual_assist.minimum_delay_ms =
      hardware_config::kUartArtificialDelayMinimumMs;
  config.visual_assist.maximum_delay_ms =
      hardware_config::kUartArtificialDelayMaximumMs;
  config.visual_assist.delay_random_seed =
      hardware_config::kUartDelayRandomSeed;
  return config;
}

relay::PhysicalSession physical_session;
proxy::ProfileState profile_state(hardware_config::kDefaultProfileIndex,
                                  hardware_config::kInitiallyEnabled);
proxy::MmbController mmb_controller(
    {hardware_config::kMmbCompensateAfterMs,
     hardware_config::kMmbBackwardRepeatMs,
     hardware_config::kMmbToggleAfterMs});
proxy::MouseAccumulator accumulator;
proxy::MovementEngine movement_engine(makeMovementConfig());
proxy::VisionLmbEngine vision_lmb_engine;
proxy::PhysicalMotionOverride physical_override(
    {hardware_config::kPhysicalOverrideWindowMs,
     hardware_config::kPhysicalOverrideSuppressDistance,
     hardware_config::kPhysicalOverrideReleaseDistance,
     hardware_config::kPhysicalOverrideReleaseQuietMs});
proxy::OutputScheduler output_scheduler(
    hardware_config::kPcOutputIntervalUs, true, 20000U);
teensy_proxy::NonblockingUsbMouseSink pc_mouse;
teensy_proxy::ActiveStatusDisplay status_display;
teensy_proxy::UartReceiver uart_receiver;

std::uint8_t latest_physical_buttons = 0;
std::uint32_t last_host_input_at_ms = 0;
std::uint32_t input_report_count = 0;
bool receiver_connected = false;
bool output_fault_latched = false;
bool uart_packet_received = false;
std::uint32_t latest_uart_sequence = 0;
std::uint32_t last_uart_packet_at_ms = 0;
std::uint32_t observed_uart_fault_events = 0;
std::uint16_t latest_profile_command_sequence = 0;
std::uint8_t latest_profile_command_result = 0; // 0 none, 1 accepted, 2 rejected
std::uint32_t latest_session_start_sequence = 0;
std::size_t catalog_cursor = proxy::kMaximumProfiles + 1U;
bool laptop_status_dirty = true;
std::uint32_t next_laptop_heartbeat_ms = 0;
bool reported_magnet_active = false;
bool reported_magnet_requested = false;
bool reported_physical_override = false;
bool reported_vision_fire_enabled = false;
bool reported_vision_fire_active = false;
char laptop_status_message[384]{};
std::size_t laptop_status_length = 0U;
std::size_t laptop_status_offset = 0U;
teensy_proxy::UartDisplayStatus uart_display_status =
    teensy_proxy::UartDisplayStatus::kNoPacket;

bool receiverIsConnected() {
  return physical_session.active();
}

void publishDisplayState() {
  status_display.request(
      teensy_proxy::makeDisplaySnapshot(profile_state, receiver_connected,
                                        uart_display_status,
                                        latest_uart_sequence));
}

void serviceLaptopUart(std::uint32_t now_ms) {
  uart_receiver.service(now_ms);

  bool display_changed = false;
  // Legacy vision records are discarded: Relay never uses camera input.
  proxy::VisualAssistPacketV1 ignored;
  while (uart_receiver.getPacket(now_ms, &ignored)) {}

  teensy_proxy::ProfileCommand command;
  while (uart_receiver.getProfileCommand(&command)) {
    latest_profile_command_result = 2;
    if (command.command_type == 2U) {
      profile_state.toggleEnabled();
      latest_profile_command_result = 1;
      physical_override.reset();
      publishDisplayState();
    } else if (command.version == 1U || command.command_type == 1U) {
      const bool accepted = proxy::updateProfileSettings(
          command.profile_index, command.strength, command.dmr_mode,
          command.dmr_strength, command.horizontal_enabled,
          command.horizontal_strength,
          command.horizontal_right ? proxy::HorizontalDirection::kRight
                                   : proxy::HorizontalDirection::kLeft,
          command.vision_scale, command.profile_id, command.occupied,
          command.quick_order);
      if (accepted && command.version == 1U &&
          teensy_proxy::saveStoredProfiles(0U, 0U)) {
        latest_profile_command_result = 1;
        profile_state.selectProfile(command.profile_index);
        movement_engine.reset();
        // Cancel a mode-changing press without making the most recently
        // consumed camera frame new again.
        vision_lmb_engine.invalidate();
        physical_override.reset();
        publishDisplayState();
      } else if (accepted && command.version == 2U) {
        latest_profile_command_result = 1;
      }
    } else if (command.command_type == 3U) {
      const bool valid = proxy::profileOccupied(command.profile_index);
      if (profile_state.selectProfile(command.profile_index)) {
        movement_engine.reset();
        vision_lmb_engine.invalidate();
        physical_override.reset();
        publishDisplayState();
      }
      latest_profile_command_result = valid ? 1 : 2;
    } else if (command.command_type == 7U) {
      catalog_cursor = 0;
      latest_profile_command_result = 1;
    } else if (command.command_type == 8U) {
      if (profile_state.changeProfile(1)) {
        movement_engine.reset(); physical_override.reset();
        publishDisplayState();
      }
      latest_profile_command_result = 1;
    } else if (command.command_type == 4U) {
      // Heartbeats acknowledge link state but never touch EEPROM.
      latest_profile_command_result = 1;
    } else if (command.command_type == 5U &&
               teensy_proxy::saveStoredProfiles(command.library_hash,
                                                 command.library_revision)) {
      latest_profile_command_result = 1;
      if (command.activate) profile_state.selectProfile(command.profile_index);
      movement_engine.reset();
      vision_lmb_engine.invalidate();
      physical_override.reset();
      publishDisplayState();
    } else if (command.command_type == 6U) {
      proxy::DeveloperEngineTuning candidate =
          movement_engine.developerTuning();
      if (proxy::setDeveloperEngineSetting(
              &candidate, command.engine_setting_id,
              command.engine_setting_value) &&
          movement_engine.applyDeveloperTuning(candidate) &&
          teensy_proxy::saveStoredEngineTuning(
              candidate, command.engine_tuning_revision)) {
        latest_profile_command_result = 1;
      }
    }
    // Report explicit rejection as well as successful/idempotent selection.
    latest_profile_command_sequence = command.sequence;
    laptop_status_dirty = true;
  }

  const auto fault_events = uart_receiver.faultEvents();
  if (fault_events != observed_uart_fault_events) {
    observed_uart_fault_events = fault_events;
    // Structurally rejected traffic fails closed. Valid=false packets and
    // expiry are already handled by VisualAssistFusion itself; repeating the
    // receiver's state check here could clear a newly queued valid packet.
    movement_engine.invalidateVisualInput();
    vision_lmb_engine.invalidate();
    uart_display_status = teensy_proxy::UartDisplayStatus::kBadPacket;
    display_changed = true;
  } else if (uart_packet_received &&
             static_cast<std::uint32_t>(now_ms - last_uart_packet_at_ms) >=
                 hardware_config::kLaptopUartStaleAfterMs &&
             uart_display_status == teensy_proxy::UartDisplayStatus::kFresh) {
    uart_display_status = teensy_proxy::UartDisplayStatus::kStale;
    vision_lmb_engine.invalidate();
    display_changed = true;
  }

  if (display_changed) {
    publishDisplayState();
  }
}

void releasePhysical() {
  latest_physical_buttons=0;
  movement_engine.reset();
  vision_lmb_engine.reset();
  physical_override.reset();
  accumulator.discardAndRelease();
}
void acceptPhysical(const relay::PhysicalInput& packet, std::uint32_t now) {
  if (physical_session.expire(now)) releasePhysical();
  if (!physical_session.accept(packet, now)) return;
  if (packet.kind == relay::InputKind::SessionStart || packet.kind == relay::InputKind::Release) {
    if (packet.kind == relay::InputKind::SessionStart)
      latest_session_start_sequence = packet.sequence;
    laptop_status_dirty = true;
    releasePhysical(); return;
  }
  if (output_fault_latched) {
    if (packet.buttons != 0) return; // Require release before accepting a new hold.
    output_fault_latched = false;
    laptop_status_dirty = true;
  }
  latest_physical_buttons=packet.buttons;
  last_host_input_at_ms=now;
  // Physical counts go straight to the output accumulator. The old camera
  // override estimator is unused in Relay and need not run hypot per packet.
  movement_engine.observePhysicalButtons(micros(), packet.buttons, profile_state);
  proxy::MouseReport report{packet.x,packet.y,packet.wheel,
      movement_engine.outputButtons(packet.buttons, profile_state)};
  accumulator.ingestPhysical(report);
  ++input_report_count;
}

void handleReceiverConnection() {
  const bool connected_now = receiverIsConnected();
  if (connected_now == receiver_connected) {
    return;
  }
  receiver_connected = connected_now;
  laptop_status_dirty = true;

  if (!receiver_connected) {
    latest_physical_buttons = 0;
    mmb_controller.update(0, millis(), profile_state);
    movement_engine.reset();
    vision_lmb_engine.reset();
    physical_override.reset();
    accumulator.discardAndRelease();
  }
  publishDisplayState();
}

void serviceMovement(std::uint32_t now_us) {
  // MovementEngine owns the phase-preserving 1 ms gate. Calling it on every
  // loop avoids a second clock gate that could add drift or unnecessary lag.
  // Relay accepts physical button state only. Legacy visual input is never
  // admitted to this output path; existing recoil engines remain unchanged.
  const auto recoil_input_buttons = latest_physical_buttons;
  const auto recoil = movement_engine.update(
      now_us, recoil_input_buttons, profile_state);
  if (recoil.x != 0.0 || recoil.y != 0.0) {
    accumulator.addRecoilMovement(recoil);
  }
  accumulator.observeButtons(movement_engine.outputButtons(recoil_input_buttons, profile_state));
  const bool magnet_active = movement_engine.visualMagnetActive();
  const bool magnet_requested = movement_engine.visualMagnetRequested();
  const bool override_active = physical_override.suppressed();
  const auto firing = vision_lmb_engine.snapshot();
  if (magnet_active != reported_magnet_active ||
      magnet_requested != reported_magnet_requested ||
      override_active != reported_physical_override ||
      firing.fire_enabled != reported_vision_fire_enabled ||
      firing.synthetic_down != reported_vision_fire_active) {
    reported_magnet_active = magnet_active;
    reported_magnet_requested = magnet_requested;
    reported_physical_override = override_active;
    reported_vision_fire_enabled = firing.fire_enabled;
    reported_vision_fire_active = firing.synthetic_down;
    laptop_status_dirty = true;
  }
}

void serviceMmbControl(std::uint32_t now_ms) {
  const auto control =
      mmb_controller.update(latest_physical_buttons, now_ms, profile_state);
  if (control.uiDirty()) {
    publishDisplayState();
    laptop_status_dirty = true;
  }
}

void serviceLaptopStatus(std::uint32_t now_ms) {
  if (laptop_status_offset < laptop_status_length) {
    const int available = Serial1.availableForWrite();
    if (available > 0) {
      const std::size_t remaining = laptop_status_length - laptop_status_offset;
      const std::size_t chunk = std::min<std::size_t>(remaining,
          static_cast<std::size_t>(available));
      Serial1.write(reinterpret_cast<const std::uint8_t*>(laptop_status_message) +
                        laptop_status_offset,
                    chunk);
      laptop_status_offset += chunk;
      if (laptop_status_offset == laptop_status_length) {
        laptop_status_offset = 0U;
        laptop_status_length = 0U;
        next_laptop_heartbeat_ms = now_ms + 200U;
      }
    }
    return;
  }
  if (!laptop_status_dirty &&
      static_cast<std::int32_t>(now_ms - next_laptop_heartbeat_ms) < 0) {
    // Send one bounded catalog record at a time, using the same nonblocking
    // UART writer. Physical input and USB dispatch remain higher priority.
    if (catalog_cursor <= proxy::kMaximumProfiles) {
      int n = 0;
      if (catalog_cursor == proxy::kMaximumProfiles) {
        n = snprintf(laptop_status_message, sizeof(laptop_status_message), "RCAT,END\n");
      } else {
        const auto& p = proxy::profileAt(catalog_cursor);
        // Hex encoding prevents names from creating extra CSV records.
        char name[97]{};
        const char* source = p.name ? p.name : "Profile";
        const char* hex = "0123456789ABCDEF";
        for (std::size_t i=0; i<48 && source[i]; ++i) {
          const auto c = static_cast<unsigned char>(source[i]);
          name[2*i]=hex[c>>4]; name[2*i+1]=hex[c&15];
        }
        n = snprintf(laptop_status_message, sizeof(laptop_status_message),
            "RCAT,%u,%u,%u,%s\n", static_cast<unsigned>(catalog_cursor),
            static_cast<unsigned>(p.occupied), static_cast<unsigned>(p.quick_order), name);
      }
      ++catalog_cursor;
      if (n>0 && n<static_cast<int>(sizeof(laptop_status_message))) {
        laptop_status_length=n; laptop_status_offset=0;
      }
    }
    return;
  }
  const auto& profile = profile_state.profile();
  const auto& stats = uart_receiver.stats();
  const auto visual = movement_engine.visualSnapshot();
  const auto firing = vision_lmb_engine.snapshot();
  const int length = snprintf(
      laptop_status_message, sizeof(laptop_status_message),
      "V105,%u,%u,%u,%u,%.2f,%.2f,%u,%.2f,%lu,%lu,%u,%u,%u,%u,%.1f,%u,%u,%u,%lu,%.4f,%lu,%lu,%lu,RELAY1,%u,%lu,0.1.4,%u,%lu,%lu,%u,%lu,%u\n",
      static_cast<unsigned>(latest_profile_command_sequence),
      static_cast<unsigned>(profile_state.index()),
      static_cast<unsigned>(profile_state.enabled()),
      static_cast<unsigned>(profile.dmr_mode), profile.strength,
      profile.dmr_strength, static_cast<unsigned>(profile.horizontal_enabled),
      profile.horizontal_strength,
      static_cast<unsigned long>(stats.frames_accepted),
      static_cast<unsigned long>(uart_receiver.faultEvents()),
      static_cast<unsigned>(visual.has_packet),
      static_cast<unsigned>(visual.contributing),
      static_cast<unsigned>(movement_engine.visualMagnetActive()),
      static_cast<unsigned>(physical_override.suppressed()),
      physical_override.windowDistance(),
      static_cast<unsigned>(movement_engine.visualMagnetRequested()),
      static_cast<unsigned>(firing.fire_enabled),
      static_cast<unsigned>(firing.synthetic_down),
      static_cast<unsigned long>(firing.presses_started), profile.vision_scale,
      static_cast<unsigned long>(teensy_proxy::storedProfileLibraryHash()),
      static_cast<unsigned long>(teensy_proxy::storedProfileLibraryRevision()),
      static_cast<unsigned long>(teensy_proxy::storedEngineTuningRevision()),
      static_cast<unsigned>(physical_session.active()),
      static_cast<unsigned long>(input_report_count),
      static_cast<unsigned>(sizeof(proxy::OutputMouseAxis) * 8U),
      static_cast<unsigned long>(output_scheduler.stats().skipped_slots),
      static_cast<unsigned long>(output_scheduler.stats().backpressure_events),
      static_cast<unsigned>(output_fault_latched),
      static_cast<unsigned long>(latest_session_start_sequence),
      static_cast<unsigned>(latest_profile_command_result));
  if (length > 0 && length < static_cast<int>(sizeof(laptop_status_message))) {
    laptop_status_length = static_cast<std::size_t>(length);
    laptop_status_offset = 0U;
    laptop_status_dirty = false;
  }
}

void serviceDiagnostics(std::uint32_t now_ms) {
#if PROXY_ENABLE_SERIAL_DIAGNOSTICS
  static std::uint32_t next_at_ms = 0;
  if (static_cast<std::int32_t>(now_ms - next_at_ms) < 0) {
    return;
  }
  next_at_ms = now_ms + 1000;
  Serial.printf("in=%lu out=%lu late=%lu skipped=%lu busy=%lu "
                "btn_q_overflow=%lu fuse=%lu bad_fuse=%lu profile=%u on=%u\n",
                static_cast<unsigned long>(input_report_count),
                static_cast<unsigned long>(
                    output_scheduler.stats().reports_sent),
                static_cast<unsigned long>(
                    output_scheduler.stats().maximum_lateness_us),
                static_cast<unsigned long>(
                    output_scheduler.stats().skipped_slots),
                static_cast<unsigned long>(
                    output_scheduler.stats().backpressure_events),
                static_cast<unsigned long>(accumulator.buttonQueueOverflows()),
                static_cast<unsigned long>(
                    accumulator.stats().fused_engine_updates),
                static_cast<unsigned long>(
                    accumulator.stats().rejected_non_finite_updates),
                static_cast<unsigned>(profile_state.index() + 1),
                static_cast<unsigned>(profile_state.enabled()));
#else
  (void)now_ms;
#endif
}

}  // namespace

void setup() {
#if PROXY_ENABLE_SERIAL_DIAGNOSTICS
  Serial.begin(115200);
#endif
  teensy_proxy::loadStoredProfiles();
  proxy::DeveloperEngineTuning stored_engine_tuning{};
  std::uint32_t stored_engine_revision = 0U;
  if (teensy_proxy::loadStoredEngineTuning(
          &stored_engine_tuning, &stored_engine_revision)) {
    movement_engine.applyDeveloperTuning(stored_engine_tuning);
  }
  vision_lmb_engine.reset();
  pc_mouse.begin();
  uart_receiver.setPhysicalCallback(acceptPhysical);
  uart_receiver.begin();
  status_display.begin(
      teensy_proxy::makeDisplaySnapshot(profile_state, receiver_connected,
                                        uart_display_status,
                                        latest_uart_sequence));
  last_host_input_at_ms = millis();
}

void loop() {
  if (physical_session.expire(millis())) releasePhysical();
  handleReceiverConnection();
  const std::uint32_t now_ms = millis();
  serviceMmbControl(now_ms);
  serviceLaptopUart(now_ms);

  const std::uint32_t now_us = micros();
  if (physical_session.active() && !output_fault_latched) serviceMovement(now_us);
  output_scheduler.service(now_us, accumulator, pc_mouse);
  if (output_scheduler.takeOutputFault()) {
    releasePhysical();
    output_fault_latched = true;
    laptop_status_dirty = true;
  }
  serviceLaptopStatus(now_ms);

  // SPI display service is deliberately lowest priority. It cannot delay a
  // pending HID report, a generated correction, or recent physical input.
  const auto visual = movement_engine.visualSnapshot();
  const std::uint32_t display_now_ms = millis();
  if (!accumulator.hasPendingReport() && !movement_engine.active() &&
      !visual.contributing &&
      static_cast<std::uint32_t>(display_now_ms - last_host_input_at_ms) >=
          hardware_config::kTftInputQuietTimeMs) {
    status_display.service(display_now_ms);
  }
  serviceDiagnostics(display_now_ms);
}

