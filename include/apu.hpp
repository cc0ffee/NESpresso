#pragma once
#include <array>
#include <cstdint>
#include <vector>

class APU {
public:
    APU();

    void apu_writeReg(std::uint16_t addr, std::uint8_t val);
    std::uint8_t apu_read(std::uint8_t open_bus);
    void step();

    std::vector<float> samples_{};

private:
    struct Pulse {
        bool enabled{false};
        bool is_pulse1{false};

        std::uint8_t duty{0};
        bool length_halt{false};
        bool constant_volume{false};
        std::uint8_t volume{0};

        bool env_start{false};
        std::uint8_t env_divider{0};
        std::uint8_t env_decay{0};

        bool sweep_enabled{false};
        std::uint8_t sweep_period{0};
        bool sweep_negate{false};
        std::uint8_t sweep_shift{0};
        bool sweep_reload{false};
        std::uint8_t sweep_divider{0};

        std::uint16_t timer_period{0};
        std::uint16_t timer{0};
        std::uint8_t seq_pos{0};
        std::uint8_t length_counter{0};

        std::uint16_t sweep_target() const;
        bool sweep_muted() const;
        void step_timer();
        void step_envelope();
        void step_sweep();
        void step_length();
        std::uint8_t output() const;
    };

    struct Triangle {
        bool enabled{false};
        bool control_flag{false};
        std::uint8_t linear_reload_val{0};
        std::uint8_t linear_counter{0};
        bool linear_reload{false};

        std::uint16_t timer_period{0};
        std::uint16_t timer{0};
        std::uint8_t seq_pos{0};
        std::uint8_t length_counter{0};

        void step_timer();
        void step_linear();
        void step_length();
        std::uint8_t output() const;
    };

    struct Noise {
        bool enabled{false};
        bool length_halt{false};
        bool constant_volume{false};
        std::uint8_t volume{0};

        bool env_start{false};
        std::uint8_t env_divider{0};
        std::uint8_t env_decay{0};

        bool mode{false};
        std::uint16_t timer_period{4};
        std::uint16_t timer{0};
        std::uint16_t shift_reg{1};
        std::uint8_t length_counter{0};

        void step_timer();
        void step_envelope();
        void step_length();
        std::uint8_t output() const;
    };

    Pulse pulse1_{};
    Pulse pulse2_{};
    Triangle triangle_{};
    Noise noise_{};
    bool dmc_enabled_{false};

    bool mode5_{false};
    bool irq_inhibit_{false};
    bool frame_irq_{false};
    std::uint32_t frame_cycle_{0};
    bool even_cycle_{false};

    double sample_clock_{0.0};
    float sample_sum_{0.0f};
    int sample_count_{0};
    float hp_prev_x_{0.0f};
    float hp_prev_y_{0.0f};

    void clock_quarter_frame();
    void clock_half_frame();
    float mix_output() const;
};
