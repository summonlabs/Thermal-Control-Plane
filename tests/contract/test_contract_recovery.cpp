// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

TCPLANE_CASE(recovery, a_new_hottest_sensor_is_an_advance_whatever_its_numbers_are) {
    ThermalPolicy policy = ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1});
    policy.recovery_dwell = Duration::from_millis_unchecked(0);
    policy.recovery_min_observations = 2;
    const ThermalLimitSet limits = usual_limits(kHall);
    LimitRegistry registry;
    TCPLANE_STATUS_OK(registry.put(limits));
    EvidenceStore evidence;
    TCPLANE_STATUS_OK(evidence.reset(EvidenceGeneration{1}, TopologyGeneration{1}));
    const auto give = [&](std::uint64_t sensor, std::int32_t milli_celsius, std::uint64_t sequence, Tick at) {
        return evidence
            .ingest(make_batch(EvidenceGeneration{1}, TopologyGeneration{1},
                               {make_observation(kHall, SensorRef{sensor}, at, milli_celsius,
                                                 ObservationSequence{sequence})}),
                    at)
            .has_value();
    };
    ThermalEnvironment environment;
    environment.evidence = &evidence;
    environment.limits = &registry;
    environment.topology_generation = TopologyGeneration{1};
    PolicyInput input;
    input.current_mode = ThermalMode::Constrained;
    TCPLANE_CHECK(give(1, 50000, 5000, Tick{10}));
    TCPLANE_CHECK(give(2, 40000, 7, Tick{10}));
    input.now = Tick{10};
    PolicyOutcome outcome = evaluate_policy(policy, environment, input);
    TCPLANE_CHECK_EQ(outcome.gate.samples, std::uint32_t{1});

    TCPLANE_PHASE("the same evidence again is no advance");
    input.gate = outcome.gate;
    outcome = evaluate_policy(policy, environment, input);
    TCPLANE_CHECK_EQ(outcome.gate.samples, std::uint32_t{1});

    TCPLANE_PHASE("the other sensor becomes the hottest one");
    TCPLANE_CHECK(give(2, 55000, 8, Tick{20}));
    input.now = Tick{20};
    input.gate = outcome.gate;
    outcome = evaluate_policy(policy, environment, input);
    TCPLANE_CHECK_EQ(outcome.gate.samples, std::uint32_t{2});
    TCPLANE_CHECK(outcome.mode == ThermalMode::Recovery);
}
