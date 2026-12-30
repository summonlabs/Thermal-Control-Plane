// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

namespace {

void absent(ThermalLimitSet& limits, LimitKind kind) { limits[kind] = Threshold{}; }

}  // namespace

TCPLANE_CASE(limits, the_order_holds_across_absent_thresholds) {
    ThermalLimitSet limits = make_limits(kHall, 90000, 0, 80000, 95000, 105000);
    absent(limits, LimitKind::Warning);
    TCPLANE_STATUS_ERROR_CODE(validate(limits), ErrorCode::LIMIT_ORDER_INVALID);
    limits = make_limits(kHall, 70000, 0, 0, 0, 60000);
    absent(limits, LimitKind::Warning);
    absent(limits, LimitKind::Derate);
    absent(limits, LimitKind::Critical);
    TCPLANE_STATUS_ERROR_CODE(validate(limits), ErrorCode::LIMIT_ORDER_INVALID);
    limits[LimitKind::Shutdown].milli_celsius = 70000;
    TCPLANE_STATUS_OK(validate(limits));
}

TCPLANE_CASE(limits, withdrawn_limits_do_not_come_back_with_an_old_generation) {
    LimitRegistry registry{4};
    ThermalLimitSet limits = usual_limits(kHall);
    limits.generation = LimitGeneration{3};
    TCPLANE_STATUS_OK(registry.put(limits));
    TCPLANE_STATUS_OK(registry.remove(kHall, LimitGeneration{5}));
    for (const std::uint64_t late : {1U, 3U, 4U, 5U}) {
        limits.generation = LimitGeneration{late};
        TCPLANE_STATUS_ERROR_CODE(registry.put(limits), ErrorCode::STALE_OBJECT_GENERATION);
    }
    TCPLANE_CHECK(registry.find(kHall) == nullptr);
    limits.generation = LimitGeneration{6};
    TCPLANE_STATUS_OK(registry.put(limits));
    TCPLANE_CHECK(registry.find(kHall) != nullptr);
}

TCPLANE_CASE(limits, a_ceiling_above_the_whole_is_refused) {
    TCPLANE_STATUS_ERROR_CODE(validate(usual_limits(kHall, 10001)), ErrorCode::OUT_OF_RANGE);
    TCPLANE_STATUS_OK(validate(usual_limits(kHall, 10000)));
}
