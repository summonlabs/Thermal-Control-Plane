// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(coordination, a_notice_about_one_scope_carries_its_numbers) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission({kHall, kAnnex}));
    TCPLANE_CHECK(plant.observe(kHall, 90000));
    AuthorityAttempt attempt = plant.attempt(AttemptKind::RequestCoordination);
    attempt.coordination_kind = CoordinationKind::PlacementConstraint;
    attempt.facility_wide = false;
    attempt.scope = kAnnex;
    TCPLANE_CHECK(plant.runtime->authorize(attempt).value().verdict == AuthorityVerdict::Granted);
    const std::vector<CoordinationRequest> notices = plant.runtime->drain_outbound();
    TCPLANE_CHECK_EQ(notices.size(), std::size_t{1});
    TCPLANE_CHECK(notices.front().scope == kAnnex);
    TCPLANE_CHECK_EQ(notices.front().headroom.milli_celsius, std::int64_t{10000});
    TCPLANE_CHECK_EQ(notices.front().derate.value(), std::uint32_t{0});
}

TCPLANE_CASE(coordination, a_notice_names_the_facility_or_a_known_scope) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    AuthorityAttempt attempt = plant.attempt(AttemptKind::RequestCoordination);
    attempt.scope = kHall;
    TCPLANE_CHECK(plant.runtime->authorize(attempt).value().code == ErrorCode::INVALID_ARGUMENT);
    attempt = plant.attempt(AttemptKind::RequestCoordination);
    attempt.facility_wide = false;
    TCPLANE_CHECK(plant.runtime->authorize(attempt).value().code == ErrorCode::INVALID_ARGUMENT);
    attempt = plant.attempt(AttemptKind::RequestCoordination);
    attempt.facility_wide = false;
    attempt.scope = kAnnex;
    TCPLANE_CHECK(plant.runtime->authorize(attempt).value().code == ErrorCode::UNKNOWN_LIMIT_SET);
    TCPLANE_CHECK_EQ(plant.runtime->outbound_size(), std::size_t{0});
}

TCPLANE_CASE(coordination, an_attempt_that_failed_has_emitted_nothing) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    {
        const BlockedStore blocked(scratch, *plant.runtime);
        TCPLANE_CHECK(!plant.runtime->authorize(plant.attempt(AttemptKind::RequestCoordination)).has_value());
    }
    TCPLANE_CHECK_EQ(plant.runtime->outbound_size(), std::size_t{0});
    TCPLANE_OK(plant.runtime->recover());
    TCPLANE_CHECK_EQ(plant.runtime->outbound_size(), std::size_t{0});
}
