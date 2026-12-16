// SPDX-FileCopyrightText: Copyright (c) 2026, OnRobot A/S
// SPDX-License-Identifier: BSD-3-Clause
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

#include <onrobot_tool_api/hex_sensor.hpp>

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        std::cerr << "Usage: onrobot_hex_read_sensor HOST PORT\nRead-only: no settings or zeroing commands.\n";
        return 2;
    }
    try
    {
        const std::string portText(argv[2]);
        std::size_t consumed = 0;
        const auto port = std::stoul(portText, &consumed);
        if (portText.empty() || portText.find_first_not_of("0123456789") != std::string::npos ||
            consumed != portText.size() || port < 1 || port > 65535)
            throw std::invalid_argument("PORT must be an integer from 1 to 65535");
        onrobot::HexSensor sensor(onrobot::tcp(argv[1], static_cast<uint16_t>(port), onrobot::ModbusSlaveId::Hex));
        const auto settings = sensor.settings();
        std::cout << "Firmware revision: " << sensor.firmwareRevision() << ", variant not detected\n"
                  << "Bias: " << settings.bias_enabled << ", filter: " << unsigned(settings.filter_mode)
                  << ", reported cycle: " << settings.cycle_time_ms << " ms\n"
                  << "sample,usable,Fx_N,Fy_N,Fz_N,Tx_Nm,Ty_Nm,Tz_Nm\n";
        bool receivedUsable = false;
        for (unsigned i = 0; i < 20; ++i)
        {
            const auto state = sensor.state();
            const auto usable = state.usable();
            receivedUsable = receivedUsable || usable;
            std::cout << state.source_token << ',' << usable;
            for (auto value : state.force_n) std::cout << ',' << value;
            for (auto value : state.torque_nm) std::cout << ',' << value;
            std::cout << '\n';
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if (!receivedUsable) std::cerr << "No healthy advancing HEX samples received.\n";
        return receivedUsable ? 0 : 1;
    }
    catch (const std::exception &error)
    {
        std::cerr << "HEX read failed: " << error.what() << '\n';
        return 1;
    }
}
