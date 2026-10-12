#pragma once
#include <cstdint>

namespace mpsm {
// GPIO numbers, NOT development-board D labels or LCD connector pins.
// Only the user-identified V2 specimen with the recorded dump hash is covered.
struct V2Profile {
  static constexpr std::uint8_t encoder_phase = 4;
  static constexpr std::uint8_t encoder_interrupt = 5; // FALLING
  // Physical stage10 observation: legacy electrical sign is CCW-positive.
  // Normalize once here so every frontend receives CW-positive detents.
  static constexpr std::int8_t encoder_direction = -1;
  static constexpr std::uint8_t button = 0;            // active low; boot strap
  static constexpr std::uint8_t uart_tx = 1;
  static constexpr std::uint8_t uart_rx = 3;
  static constexpr std::uint8_t panel_reset = 2;       // reset-like waveform
  static constexpr std::uint8_t pixel_strobe = 12;
  static constexpr std::uint8_t serial_data = 13;
  static constexpr std::uint8_t serial_clock = 14;
  static constexpr std::uint8_t register_select = 15;  // low during framed commands
  static constexpr std::uint16_t width = 854;
  static constexpr std::uint16_t height = 480;
  static constexpr std::uint32_t uart_baud = 512000; // stock literal 0x0007d000
  static constexpr std::uint32_t stock_spi_hz = 40000000;
  static constexpr std::uint32_t conservative_spi_hz = 1000000;
  static constexpr bool may_drive(std::uint8_t gpio) {
    return gpio == panel_reset || gpio == pixel_strobe || gpio == register_select;
  }
};
} // namespace mpsm
