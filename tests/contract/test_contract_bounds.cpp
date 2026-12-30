// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(bounds, a_durable_runtime_takes_only_what_one_generation_holds) {
    const Scratch scratch;
    Plant plant;
    RuntimeOptions options;
    options.store_path = scratch.file("plane.state");
    options.bounds.max_audit_records = 4097;
    TCPLANE_CHECK(!plant.start(options));
    TCPLANE_CHECK(plant.refused == ErrorCode::INVALID_ARGUMENT);
    options.bounds = RuntimeBounds{};
    options.bounds.max_replay_records = 4000;
    TCPLANE_CHECK(!plant.start(options));
    TCPLANE_CHECK(plant.refused == ErrorCode::INVALID_ARGUMENT);
    TCPLANE_PHASE("a volatile runtime writes no generation");
    options.store_path.clear();
    TCPLANE_CHECK(plant.start(options));
}

TCPLANE_CASE(bounds, full_tails_stay_durable) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    for (int index = 0; index < 300; ++index) {
        AuthorityAttempt attempt = plant.attempt(index % 2 == 0 ? AttemptKind::RequestDerate
                                                                : AttemptKind::RequestCoordination);
        attempt.key = IdempotencyKey::parse(std::string(60, 'k') + std::to_string(1000 + index)).value();
        TCPLANE_OK(plant.runtime->authorize(attempt));
        if (plant.runtime->outbound_size() > 200) {
            TCPLANE_CHECK(!plant.runtime->drain_outbound().empty());
        }
    }
    TCPLANE_STATUS_OK(plant.runtime->close());
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK_EQ(plant.runtime->directive_tail(1000).size(), std::size_t{150});
}
