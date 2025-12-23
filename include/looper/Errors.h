#pragma once

#include <cstdint>

namespace android {

using status_t = int32_t;

constexpr status_t OK = 0;
constexpr status_t UNKNOWN_ERROR = -2147483648LL;
constexpr status_t NO_MEMORY = -12;
constexpr status_t NO_INIT = -19;
constexpr status_t BAD_VALUE = -22;
constexpr status_t INVALID_OPERATION = -38;
constexpr status_t NAME_NOT_FOUND = -2;
constexpr status_t ALREADY_EXISTS = -17;

} // namespace android
