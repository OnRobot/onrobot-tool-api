// SPDX-FileCopyrightText: Copyright (c) 2026, OnRobot A/S
// SPDX-License-Identifier: BSD-3-Clause
#include <onrobot_tool_api/rg2ft_gripper.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr auto freshness_timeout = 100ms;

void usage(std::ostream &out)
{
    out << "Usage: rg2ft_read_sensors IPV4 [PORT [SAMPLES]]\n"
        << "       rg2ft_read_sensors --help\n"
        << "Read only. PORT: 1-65535 (default 502). SAMPLES: 1-500 (default 50).\n"
        << "Single unit; 20 ms between reads; 10 s observation deadline; "
        << "250 ms I/O timeouts.\n";
}

unsigned number(std::string_view text, unsigned minimum, unsigned maximum)
{
    unsigned value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() ||
        value < minimum || value > maximum)
        throw std::invalid_argument("Invalid numeric argument");
    return value;
}

void validateAddress(std::string_view address)
{
    for (unsigned part = 0; part < 4; ++part)
    {
        const auto dot = address.find('.');
        if ((part < 3) != (dot != std::string_view::npos))
            throw std::invalid_argument("Use a numeric IPv4 address");
        const auto octet = address.substr(0, dot);
        if (octet.size() > 1 && octet.front() == '0')
            throw std::invalid_argument("Use IPv4 octets without leading zeros");
        number(octet, 0, 255);
        if (part < 3) address.remove_prefix(dot + 1);
    }
}

const char *observation(onrobot::Rg2FtTokenObservation value)
{
    using O = onrobot::Rg2FtTokenObservation;
    switch (value)
    {
    case O::Initial: return "initial";
    case O::Unchanged: return "unchanged";
    case O::Advanced: return "advanced";
    case O::Wrapped: return "wrapped";
    case O::Discontinuity: return "discontinuity";
    case O::ObservationGap: return "observation_gap";
    }
    return "unknown";
}

template<class Reading>
void health(const Reading &reading, Clock::time_point received, Clock::time_point now)
{
    const auto &fresh = reading.freshness;
    // usable() belongs to the returned snapshot. Also check its age at display.
    const bool usable_now = reading.usable() && now >= received &&
        now - received < freshness_timeout && fresh.last_update_at &&
        now >= *fresh.last_update_at && now - *fresh.last_update_at < freshness_timeout;
    std::cout << " status=" << reading.status << " valid=" << reading.valid
              << " timed_out=" << reading.timed_out
              << " recent_update=" << fresh.recent_update
              << " usable_at_receive=" << reading.usable()
              << " usable_now=" << usable_now
              << " token=" << reading.source_token
              << " observation=" << observation(fresh.observation)
              << " last_update_age_ms=";
    if (fresh.last_update_at)
        std::cout << std::chrono::duration<double, std::milli>(now - *fresh.last_update_at).count();
    else
        std::cout << "unavailable";
    if (!usable_now) std::cout << " diagnostic-only";
    std::cout << '\n';
}

void finger(const char *name, const onrobot::Rg2FtFingerState &value,
            Clock::time_point received, Clock::time_point now)
{
    const auto &ft = value.force_torque;
    std::cout << name << ".force_n=" << ft.force_n[0] << ',' << ft.force_n[1] << ',' << ft.force_n[2]
              << " torque_nm=" << ft.torque_nm[0] << ',' << ft.torque_nm[1] << ',' << ft.torque_nm[2]
              << " warning=" << ft.warning;
    health(ft, received, now);
    std::cout << name << ".proximity_mm=" << value.proximity.distance_mm;
    health(value.proximity, received, now);
}
} // namespace

int main(int argc, char **argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--help")
    {
        usage(std::cout);
        return 0;
    }
    unsigned port = 502;
    unsigned samples = 50;
    try
    {
        if (argc < 2 || argc > 4) throw std::invalid_argument("Expected an IPv4 address and optional port/sample count");
        validateAddress(argv[1]);
        if (argc >= 3) port = number(argv[2], 1, 65535);
        if (argc == 4) samples = number(argv[3], 1, 500);
    }
    catch (const std::invalid_argument &error)
    {
        std::cerr << error.what() << '\n';
        usage(std::cerr);
        return 2;
    }

    try
    {
        const auto deadline = Clock::now() + 10s;
        // No motion limits: move() is disabled. Construction and state() only read.
        onrobot::Rg2FtGripper gripper(onrobot::tcp(
            argv[1], static_cast<uint16_t>(port), onrobot::ModbusSlaveId::Single,
            onrobot::Timeout{250, 250, 250}));
        gripper.setFreshnessTimeout(freshness_timeout); // Host setting only.
        std::cout << std::fixed << std::setprecision(3)
                  << "RG2-FT firmware_revision=unavailable\n"
                  << "Independent x,y,z channels as reported; host-observed freshness only.\n";
        for (unsigned sample = 0; sample < samples; ++sample)
        {
            if (Clock::now() >= deadline)
            {
                std::cerr << "Observation deadline reached\n";
                return 1;
            }
            const auto state = gripper.state();
            const auto now = Clock::now();
            if (now >= deadline)
            {
                std::cerr << "Observation deadline reached\n";
                return 1;
            }
            std::cout << "sample=" << sample + 1 << " native_width_mm=" << state.native_width_mm
                      << " busy=" << state.busy << " grip_detected=" << state.grip_detected
                      << " received_age_ms="
                      << std::chrono::duration<double, std::milli>(now - state.received_at).count()
                      << " mechanical_freshness=unavailable\n";
            finger("left", state.left, state.received_at, now);
            finger("right", state.right, state.received_at, now);
            if (sample + 1 < samples)
                std::this_thread::sleep_until(std::min(deadline, Clock::now() + 20ms));
        }
    }
    catch (const onrobot::DeviceError &error)
    {
        std::cerr << "RG2-FT read failed: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
