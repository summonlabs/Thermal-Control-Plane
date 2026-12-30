// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include <cstdint>
#include <limits>

#include "contract/plant.hpp"

TCPLANE_CASE(quantity, a_product_is_exact_or_refused) {
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    const struct {
        std::int64_t a;
        std::int64_t b;
    } too_large[] = {{kMax, 2}, {2, kMax}, {kMin, 2}, {2, kMin}, {kMin, -1}, {-1, kMin}, {kMax, -2},
                     {-2, kMax}, {kMin, kMin}, {kMax, kMax}, {3037000500, 3037000500},
                     {-3037000500, 3037000500}, {kMin / 2, 3}, {kMin / 2 - 1, 2}};
    for (const auto& pair : too_large) {
        TCPLANE_ERROR_CODE(checked_mul(pair.a, pair.b), ErrorCode::ARITHMETIC_OVERFLOW);
    }
    TCPLANE_CHECK_EQ(checked_mul(kMin / 2, 2).value(), kMin);
    TCPLANE_CHECK_EQ(checked_mul(-1, kMax).value(), -kMax);
    TCPLANE_CHECK_EQ(checked_mul(3037000499, 3037000499).value(), std::int64_t{9223372030926249001});
    for (std::int64_t a = -40; a <= 40; ++a) {
        for (std::int64_t b = -40; b <= 40; ++b) {
            TCPLANE_CHECK_EQ(checked_mul(a, b).value(), a * b);
        }
    }
}
