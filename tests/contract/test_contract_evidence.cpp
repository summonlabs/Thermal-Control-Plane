// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"

namespace {

constexpr FreshnessWindow kWindow{Duration::from_millis_unchecked(1000)};

bool give(EvidenceStore& store, std::uint64_t sensor, Tick at, std::uint64_t sequence, Tick now,
          EvidenceGeneration generation = EvidenceGeneration{1}) {
    return store
        .ingest(make_batch(generation, TopologyGeneration{1},
                           {make_observation(kHall, SensorRef{sensor}, at, 50000,
                                             ObservationSequence{sequence}, generation)}),
                now)
        .has_value();
}

}  // namespace

TCPLANE_CASE(evidence, a_recovery_point_holds_for_every_sensor_until_it_reports) {
    EvidenceStore store;
    TCPLANE_STATUS_OK(store.reset(EvidenceGeneration{1}, TopologyGeneration{1}));
    TCPLANE_CHECK(give(store, 1, Tick{10}, 1, Tick{10}));
    TCPLANE_CHECK(give(store, 2, Tick{10}, 1, Tick{10}));
    store.require_revalidation(Tick{20});
    TCPLANE_CHECK(give(store, 1, Tick{25}, 2, Tick{25}));
    TCPLANE_PHASE("the other sensor still reports what it saw before the recovery");
    ScopeEvidenceView view = store.view(kHall, Tick{25}, kWindow);
    TCPLANE_CHECK_EQ(view.fresh_measured, std::size_t{1});
    TCPLANE_CHECK_EQ(view.awaiting_revalidation, std::size_t{1});
    TCPLANE_CHECK(!evaluate_headroom(nullptr, view).governing.known());
    TCPLANE_CHECK(give(store, 2, Tick{26}, 2, Tick{26}));
    view = store.view(kHall, Tick{26}, kWindow);
    TCPLANE_CHECK(view.all_fresh_measured);
}

TCPLANE_CASE(evidence, a_measurement_from_before_the_recovery_is_late_in_any_generation) {
    EvidenceStore store;
    TCPLANE_STATUS_OK(store.reset(EvidenceGeneration{1}, TopologyGeneration{1}));
    store.require_revalidation(Tick{20});
    TCPLANE_STATUS_OK(store.advance_generation(EvidenceGeneration{1}, EvidenceGeneration{2},
                                               TopologyGeneration{1}));
    TCPLANE_CHECK(give(store, 1, Tick{15}, 1, Tick{25}, EvidenceGeneration{2}));
    TCPLANE_CHECK_EQ(store.view(kHall, Tick{25}, kWindow).fresh_measured, std::size_t{0});
    TCPLANE_CHECK(give(store, 1, Tick{25}, 2, Tick{25}, EvidenceGeneration{2}));
    TCPLANE_CHECK_EQ(store.view(kHall, Tick{25}, kWindow).fresh_measured, std::size_t{1});
}

TCPLANE_CASE(evidence, values_nobody_defined_are_refused) {
    EvidenceStore store;
    TCPLANE_STATUS_OK(store.reset(EvidenceGeneration{1}, TopologyGeneration{1}));
    const auto submit = [&](const TemperatureObservation& observation) {
        return store.ingest(make_batch(EvidenceGeneration{1}, TopologyGeneration{1}, {observation}),
                            Tick{10});
    };
    TemperatureObservation observation =
        make_observation(kHall, SensorRef{1}, Tick{10}, 0, ObservationSequence{1});
    observation.quality = static_cast<ObservationQuality>(9);
    observation.reason = EvidenceReason::SensorFaulted;
    TCPLANE_ERROR_CODE(submit(observation), ErrorCode::INVALID_ARGUMENT);
    observation.quality = ObservationQuality::Unavailable;
    observation.reason = static_cast<EvidenceReason>(77);
    TCPLANE_ERROR_CODE(submit(observation), ErrorCode::INVALID_ARGUMENT);
    observation = make_observation(kHall, SensorRef{1}, Tick{10}, -300000, ObservationSequence{1});
    TCPLANE_ERROR_CODE(submit(observation), ErrorCode::OUT_OF_RANGE);
    TCPLANE_CHECK_EQ(store.sensor_count(), std::size_t{0});
}
