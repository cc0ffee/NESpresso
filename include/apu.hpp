#pragma once
#include <cstdint>

class APU {
public:
    APU() = default;

    void apu_writeReg(std::uint16_t addr, std::uint8_t val);
    std::uint8_t apu_read(std::uint8_t open_bus);
    void step();

private:
    bool pulse1_enabled_{false};
    bool pulse2_enabled_{false};
    bool triangle_enabled_{false};
    bool noise_enabled_{false};
    bool dmc_enabled_{false};

    bool mode5_{false};
    bool irq_inhibit_{false};
    bool frame_irq_{false};
    std::uint32_t frame_cycle_{0};
    bool even_cycle_{false};

    void clock_quarter_frame();
    void clock_half_frame();
};
