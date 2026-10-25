#include "apu.hpp"

namespace {

constexpr std::array<std::uint8_t, 32> length_table = {
    10, 254, 20,  2, 40,  4, 80,  6, 160,  8, 60, 10, 14, 12, 26, 14,
    12,  16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30
};

constexpr std::array<std::array<std::uint8_t, 8>, 4> duty_table = {{
    {0, 1, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 0, 0, 0, 0, 0},
    {0, 1, 1, 1, 1, 0, 0, 0},
    {1, 0, 0, 1, 1, 1, 1, 1}
}};

constexpr std::array<std::uint8_t, 32> triangle_table = {
    15, 14, 13, 12, 11, 10,  9,  8,  7,  6,  5,  4,  3,  2,  1,  0,
     0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15
};

constexpr std::array<std::uint16_t, 16> noise_table = {
    4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068
};

constexpr double cpu_clock_hz = 1789773.0;
constexpr double sample_rate_hz = 44100.0;
constexpr double cycles_per_sample = cpu_clock_hz / sample_rate_hz;

}

APU::APU() {
    pulse1_.is_pulse1 = true;
    pulse2_.is_pulse1 = false;
    samples_.reserve(1024);
}

std::uint16_t APU::Pulse::sweep_target() const {
    const std::uint16_t change = timer_period >> sweep_shift;
    if (sweep_negate) {
        const int target = static_cast<int>(timer_period) - static_cast<int>(change) - (is_pulse1 ? 1 : 0);
        return static_cast<std::uint16_t>(target < 0 ? 0 : target);
    }
    return static_cast<std::uint16_t>(timer_period + change);
}

bool APU::Pulse::sweep_muted() const {
    return timer_period < 8 || sweep_target() > 0x07FF;
}

void APU::Pulse::step_timer() {
    if (timer == 0) {
        timer = timer_period;
        seq_pos = (seq_pos + 1) & 7;
    } else {
        --timer;
    }
}

void APU::Pulse::step_envelope() {
    if (!env_start) {
        if (env_divider == 0) {
            env_divider = volume;
            if (env_decay > 0) {
                --env_decay;
            } else if (length_halt) {
                env_decay = 15;
            }
        } else {
            --env_divider;
        }
    } else {
        env_start = false;
        env_decay = 15;
        env_divider = volume;
    }
}

void APU::Pulse::step_sweep() {
    if (sweep_divider == 0 && sweep_enabled && sweep_shift > 0 && !sweep_muted()) {
        timer_period = sweep_target();
    }
    if (sweep_divider == 0 || sweep_reload) {
        sweep_divider = sweep_period;
        sweep_reload = false;
    } else {
        --sweep_divider;
    }
}

void APU::Pulse::step_length() {
    if (!length_halt && length_counter > 0) {
        --length_counter;
    }
}

std::uint8_t APU::Pulse::output() const {
    if (!enabled || length_counter == 0 || sweep_muted() || duty_table[duty][seq_pos] == 0) {
        return 0;
    }
    return constant_volume ? volume : env_decay;
}

void APU::Triangle::step_timer() {
    if (timer == 0) {
        timer = timer_period;
        if (length_counter > 0 && linear_counter > 0) {
            seq_pos = (seq_pos + 1) & 31;
        }
    } else {
        --timer;
    }
}

void APU::Triangle::step_linear() {
    if (linear_reload) {
        linear_counter = linear_reload_val;
    } else if (linear_counter > 0) {
        --linear_counter;
    }
    if (!control_flag) {
        linear_reload = false;
    }
}

void APU::Triangle::step_length() {
    if (!control_flag && length_counter > 0) {
        --length_counter;
    }
}

std::uint8_t APU::Triangle::output() const {
    if (!enabled || timer_period < 2) {
        return 0;
    }
    return triangle_table[seq_pos];
}

void APU::Noise::step_timer() {
    if (timer == 0) {
        timer = static_cast<std::uint16_t>(timer_period - 1);
        const std::uint16_t bit = mode ? ((shift_reg >> 6) & 1u) : ((shift_reg >> 1) & 1u);
        const std::uint16_t feedback = (shift_reg & 1u) ^ bit;
        shift_reg = static_cast<std::uint16_t>((shift_reg >> 1) | (feedback << 14));
    } else {
        --timer;
    }
}

void APU::Noise::step_envelope() {
    if (!env_start) {
        if (env_divider == 0) {
            env_divider = volume;
            if (env_decay > 0) {
                --env_decay;
            } else if (length_halt) {
                env_decay = 15;
            }
        } else {
            --env_divider;
        }
    } else {
        env_start = false;
        env_decay = 15;
        env_divider = volume;
    }
}

void APU::Noise::step_length() {
    if (!length_halt && length_counter > 0) {
        --length_counter;
    }
}

std::uint8_t APU::Noise::output() const {
    if (!enabled || length_counter == 0 || (shift_reg & 1u) != 0) {
        return 0;
    }
    return constant_volume ? volume : env_decay;
}

void APU::apu_writeReg(std::uint16_t addr, std::uint8_t val) {
    switch (addr) {
        case 0x4000:
            pulse1_.duty = (val >> 6) & 0x03;
            pulse1_.length_halt = (val & 0x20) != 0;
            pulse1_.constant_volume = (val & 0x10) != 0;
            pulse1_.volume = val & 0x0F;
            break;
        case 0x4001:
            pulse1_.sweep_enabled = (val & 0x80) != 0;
            pulse1_.sweep_period = (val >> 4) & 0x07;
            pulse1_.sweep_negate = (val & 0x08) != 0;
            pulse1_.sweep_shift = val & 0x07;
            pulse1_.sweep_reload = true;
            break;
        case 0x4002:
            pulse1_.timer_period = (pulse1_.timer_period & 0x0700) | val;
            break;
        case 0x4003:
            pulse1_.timer_period = (pulse1_.timer_period & 0x00FF) | (static_cast<std::uint16_t>(val & 0x07) << 8);
            if (pulse1_.enabled) {
                pulse1_.length_counter = length_table[val >> 3];
            }
            pulse1_.seq_pos = 0;
            pulse1_.env_start = true;
            break;
        case 0x4004:
            pulse2_.duty = (val >> 6) & 0x03;
            pulse2_.length_halt = (val & 0x20) != 0;
            pulse2_.constant_volume = (val & 0x10) != 0;
            pulse2_.volume = val & 0x0F;
            break;
        case 0x4005:
            pulse2_.sweep_enabled = (val & 0x80) != 0;
            pulse2_.sweep_period = (val >> 4) & 0x07;
            pulse2_.sweep_negate = (val & 0x08) != 0;
            pulse2_.sweep_shift = val & 0x07;
            pulse2_.sweep_reload = true;
            break;
        case 0x4006:
            pulse2_.timer_period = (pulse2_.timer_period & 0x0700) | val;
            break;
        case 0x4007:
            pulse2_.timer_period = (pulse2_.timer_period & 0x00FF) | (static_cast<std::uint16_t>(val & 0x07) << 8);
            if (pulse2_.enabled) {
                pulse2_.length_counter = length_table[val >> 3];
            }
            pulse2_.seq_pos = 0;
            pulse2_.env_start = true;
            break;
        case 0x4008:
            triangle_.control_flag = (val & 0x80) != 0;
            triangle_.linear_reload_val = val & 0x7F;
            break;
        case 0x400A:
            triangle_.timer_period = (triangle_.timer_period & 0x0700) | val;
            break;
        case 0x400B:
            triangle_.timer_period = (triangle_.timer_period & 0x00FF) | (static_cast<std::uint16_t>(val & 0x07) << 8);
            if (triangle_.enabled) {
                triangle_.length_counter = length_table[val >> 3];
            }
            triangle_.linear_reload = true;
            break;
        case 0x400C:
            noise_.length_halt = (val & 0x20) != 0;
            noise_.constant_volume = (val & 0x10) != 0;
            noise_.volume = val & 0x0F;
            break;
        case 0x400E:
            noise_.mode = (val & 0x80) != 0;
            noise_.timer_period = noise_table[val & 0x0F];
            break;
        case 0x400F:
            if (noise_.enabled) {
                noise_.length_counter = length_table[val >> 3];
            }
            noise_.env_start = true;
            break;
        case 0x4015:
            pulse1_.enabled = (val & 0x01) != 0;
            pulse2_.enabled = (val & 0x02) != 0;
            triangle_.enabled = (val & 0x04) != 0;
            noise_.enabled = (val & 0x08) != 0;
            dmc_enabled_ = (val & 0x10) != 0;

            if (!pulse1_.enabled) {
                pulse1_.length_counter = 0;
            }
            if (!pulse2_.enabled) {
                pulse2_.length_counter = 0;
            }
            if (!triangle_.enabled) {
                triangle_.length_counter = 0;
            }
            if (!noise_.enabled) {
                noise_.length_counter = 0;
            }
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
    if (pulse1_.length_counter > 0) {
        status |= 0x01;
    }
    if (pulse2_.length_counter > 0) {
        status |= 0x02;
    }
    if (triangle_.length_counter > 0) {
        status |= 0x04;
    }
    if (noise_.length_counter > 0) {
        status |= 0x08;
    }
    if (frame_irq_) {
        status |= 0x40;
    }
    frame_irq_ = false;
    return status;
}

void APU::clock_quarter_frame() {
    pulse1_.step_envelope();
    pulse2_.step_envelope();
    triangle_.step_linear();
    noise_.step_envelope();
}

void APU::clock_half_frame() {
    pulse1_.step_length();
    pulse1_.step_sweep();
    pulse2_.step_length();
    pulse2_.step_sweep();
    triangle_.step_length();
    noise_.step_length();
}

float APU::mix_output() const {
    const std::uint8_t p1 = pulse1_.output();
    const std::uint8_t p2 = pulse2_.output();
    const std::uint8_t tri = triangle_.output();
    const std::uint8_t noise = noise_.output();

    float pulse_out = 0.0f;
    if (p1 + p2 > 0) {
        pulse_out = 95.88f / ((8128.0f / static_cast<float>(p1 + p2)) + 100.0f);
    }

    float tnd_out = 0.0f;
    if (tri + noise > 0) {
        const float tnd_sum = (static_cast<float>(tri) / 8227.0f) +
                              (static_cast<float>(noise) / 12241.0f);
        tnd_out = 159.79f / ((1.0f / tnd_sum) + 100.0f);
    }

    return pulse_out + tnd_out;
}

void APU::step() {
    triangle_.step_timer();
    noise_.step_timer();

    even_cycle_ = !even_cycle_;
    if (even_cycle_) {
        pulse1_.step_timer();
        pulse2_.step_timer();
    }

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

    sample_sum_ += mix_output();
    ++sample_count_;
    sample_clock_ += 1.0;

    if (sample_clock_ >= cycles_per_sample) {
        sample_clock_ -= cycles_per_sample;
        const float raw = sample_sum_ / static_cast<float>(sample_count_);
        sample_sum_ = 0.0f;
        sample_count_ = 0;

        const float filtered = 0.996f * (hp_prev_y_ + raw - hp_prev_x_);
        hp_prev_x_ = raw;
        hp_prev_y_ = filtered;
        samples_.push_back(filtered);
    }
}
