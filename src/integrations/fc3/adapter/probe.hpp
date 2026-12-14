#pragma once

#include <cstdint>

namespace integrations::fc3::adapter {

void ProbeTrace();

void LogStatus(std::uint64_t frames);

}  // namespace integrations::fc3::adapter
