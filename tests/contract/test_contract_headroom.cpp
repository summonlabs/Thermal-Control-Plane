// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(headroom, a_cool_sensor_does_not_speak_for_a_missing_one) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_CHECK(plant.observe(kHall, 60000, 2));
    TCPLANE_CHECK(plant.runtime->headroom().value().state == HeadroomState::Known);

    TCPLANE_PHASE("the second sensor of the hall breaks while the first one stays cool");
    TCPLANE_CHECK(plant.fault(kHall, 2));
    const FacilityHeadroom headroom = plant.runtime->headroom().value();
    TCPLANE_CHECK(headroom.state != HeadroomState::Known);
    TCPLANE_CHECK(headroom.reason == HeadroomReason::SensorFaulted);
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Degraded);
    const auto outcome = plant.runtime->authorize(plant.derate(3000));
    TCPLANE_OK(outcome);
    TCPLANE_CHECK(outcome.value().verdict == AuthorityVerdict::Refused);
    TCPLANE_CHECK_EQ(plant.runtime->directive_tail(8).size(), std::size_t{0});
}

TCPLANE_CASE(headroom, a_stale_sensor_leaves_the_scope_unknown) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_CHECK(plant.observe(kHall, 60000, 2));
    plant.clock->advance(5001);
    TCPLANE_CHECK(plant.observe(kHall, 30000));
    TCPLANE_CHECK(plant.runtime->headroom().value().reason == HeadroomReason::EvidenceStale);
}

TCPLANE_CASE(headroom, a_measured_violation_counts_beside_a_missing_sensor) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TCPLANE_CHECK(plant.fault(kHall, 2));
    TCPLANE_CHECK(plant.observe(kHall, 97000));
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Emergency);
    TCPLANE_CHECK(plant.runtime->last_outcome().value().reason.cause ==
                  EscalationCause::CriticalLimitViolation);
}

TCPLANE_CASE(headroom, a_derived_value_neither_helps_nor_harms) {
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission());
    TemperatureObservation derived = make_observation(kHall, SensorRef{2}, plant.clock->peek(), 99000,
                                                      ObservationSequence{1});
    derived.quality = ObservationQuality::Derived;
    derived.reason = EvidenceReason::NotSupported;
    TCPLANE_OK(plant.runtime->ingest(make_batch(EvidenceGeneration{1}, TopologyGeneration{1}, {derived})));
    TCPLANE_CHECK(plant.runtime->headroom().value().state == HeadroomState::Known);
    TCPLANE_CHECK(plant.runtime->mode() == ThermalMode::Normal);
}

TCPLANE_CASE(headroom, a_missing_sensor_never_lowers_a_measured_derating) {
    ThermalPolicy policy = ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1});
    policy.allow_non_monotone_derating = true;
    policy.unknown_evidence_derate = BasisPoints::from_value_unchecked(100);
    Plant plant;
    TCPLANE_CHECK(plant.start());
    TCPLANE_CHECK(plant.commission({kHall}, policy));
    TCPLANE_CHECK(plant.observe(kHall, 97000));
    TCPLANE_CHECK_EQ(plant.runtime->assess().value().required_derate.value(), std::uint32_t{2500});
    TCPLANE_CHECK(plant.fault(kHall, 2));
    TCPLANE_CHECK_EQ(plant.runtime->assess().value().required_derate.value(), std::uint32_t{2500});
}
