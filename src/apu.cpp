#include "apu.hpp"

void APU::apu_writeReg(std::uint16_t addr, std::uint8_t val) {
    switch (addr) {
        case 0x4015:
            pulse1_enabled_ = (val & 0x01) != 0;
            pulse2_enabled_ = (val & 0x02) != 0;
            triangle_enabled_ = (val & 0x04) != 0;
            noise_enabled_ = (val & 0x08) != 0;
            dmc_enabled_ = (val & 0x10) != 0;
            break;
        case 0x4017:
            mode5_ = (val & 0x80) != 0;
            irq_inhibit_ = (val & 0x40) != 0;
            if (irq_inhibit_) {
                frame_irq_ = false;
            }
            frame_cycle_ = 0;
            if (mode5_) {
                clock_quarter_frame();
                clock_half_frame();
            }
            break;
        default:
            break;
    }
}

std::uint8_t APU::apu_read(std::uint8_t open_bus) {
    std::uint8_t status = open_bus & 0x20;
    if (frame_irq_) {
        status |= 0x40;
    }
    frame_irq_ = false;
    return status;
}

void APU::clock_quarter_frame() {}

void APU::clock_half_frame() {}

void APU::step() {
    even_cycle_ = !even_cycle_;

    ++frame_cycle_;
    if (!mode5_) {
        if (frame_cycle_ == 7457 || frame_cycle_ == 22371) {
            clock_quarter_frame();
        } else if (frame_cycle_ == 14913) {
            clock_quarter_frame();
            clock_half_frame();
        } else if (frame_cycle_ == 29828) {
            if (!irq_inhibit_) {
                frame_irq_ = true;
            }
        } else if (frame_cycle_ == 29829) {
            clock_quarter_frame();
            clock_half_frame();
            if (!irq_inhibit_) {
                frame_irq_ = true;
            }
        } else if (frame_cycle_ >= 29830) {
            if (!irq_inhibit_) {
                frame_irq_ = true;
            }
            frame_cycle_ = 0;
        }
    } else {
        if (frame_cycle_ == 7457 || frame_cycle_ == 22371) {
            clock_quarter_frame();
        } else if (frame_cycle_ == 14913 || frame_cycle_ == 37281) {
            clock_quarter_frame();
            clock_half_frame();
        } else if (frame_cycle_ >= 37282) {
            frame_cycle_ = 0;
        }
    }
}
