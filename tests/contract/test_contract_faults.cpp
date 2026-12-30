// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(faults, a_grant_that_failed_does_not_become_durable_by_a_verification) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    {
        const BlockedStore blocked(scratch, *plant.runtime);
        TCPLANE_CHECK(!plant.runtime->authorize(plant.derate(2000)).has_value());
    }
    TCPLANE_PHASE("the store works again, the runtime is still faulted");
    TCPLANE_ERROR_CODE(plant.runtime->verify_directive(DirectiveId{1}), ErrorCode::STORE_IO);
    TCPLANE_OK(plant.runtime->recover());
    TCPLANE_CHECK_EQ(plant.runtime->directive_tail(8).size(), std::size_t{0});
    TCPLANE_ERROR_CODE(plant.runtime->verify_directive(DirectiveId{1}), ErrorCode::UNKNOWN_DIRECTIVE);
}

TCPLANE_CASE(faults, a_recovery_without_any_generation_is_refused) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    for (const int slot : {0, 1}) {
        std::filesystem::remove(
            from_utf8(scratch.file("plane.state." + std::to_string(slot) + ".tcpslot")));
    }
    TCPLANE_ERROR_CODE(plant.runtime->recover(), ErrorCode::STORE_CORRUPT);
    TCPLANE_PHASE("nothing goes on from a sequence that restarted");
    TCPLANE_ERROR_CODE(plant.runtime->authorize(plant.derate(1000)), ErrorCode::STORE_IO);
}

TCPLANE_CASE(faults, a_close_reports_that_its_last_commit_failed) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    {
        const BlockedStore blocked(scratch, *plant.runtime);
        TCPLANE_STATUS_ERROR_CODE(plant.runtime->close(), ErrorCode::STORE_IO);
    }
    TCPLANE_CHECK(plant.runtime->closed());
    TCPLANE_STATUS_OK(plant.runtime->close());
    TCPLANE_PHASE("the lock is released and everything acknowledged is there");
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK_EQ(plant.runtime->policy_generation().value, std::uint64_t{1});
}

TCPLANE_CASE(faults, a_measurement_from_before_the_restart_is_not_current) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    TCPLANE_STATUS_OK(plant.runtime->close());
    TCPLANE_CHECK(plant.start_durable(scratch, Tick{2000}));
    TCPLANE_STATUS_OK(plant.runtime->publish_limits(usual_limits(kHall)));
    TCPLANE_OK(plant.runtime->ingest(make_batch(
        EvidenceGeneration{1}, TopologyGeneration{1},
        {make_observation(kHall, SensorRef{10}, Tick{1500}, 30000, ObservationSequence{50})})));
    TCPLANE_CHECK(plant.runtime->headroom().value().reason == HeadroomReason::AwaitingRevalidation);
    plant.sequence = 50;
    TCPLANE_CHECK(plant.observe(kHall, 30000));
    TCPLANE_CHECK(plant.runtime->headroom().value().state == HeadroomState::Known);
}
