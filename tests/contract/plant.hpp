// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#ifndef THERMAL_CONTROL_PLANE_TESTS_CONTRACT_PLANT_HPP
#define THERMAL_CONTROL_PLANE_TESTS_CONTRACT_PLANT_HPP

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "contract/scratch.hpp"
#include "framework.hpp"
#include "support.hpp"
#include "thermal_control_plane/runtime.hpp"

namespace tcptest {

inline const ScopeRef kHall = make_scope(1, 10, 100);
inline const ScopeRef kAnnex = make_scope(1, 11, 100);

/// Thresholds 40, 75, 85, 95 and 105 degrees.
inline ThermalLimitSet usual_limits(ScopeRef scope, std::uint32_t max_derate_bp = 4000) {
    ThermalLimitSet limits = make_limits(scope, 40000, 75000, 85000, 95000, 105000, max_derate_bp);
    limits.id = LimitSetId{scope.zone.value};
    return limits;
}

/// One runtime with a clock the case moves.
struct Plant {
    ManualClock* clock = nullptr;
    std::unique_ptr<ThermalRuntime> runtime;
    std::uint64_t sequence = 0;
    std::uint64_t request = 0;
    ErrorCode refused = ErrorCode::NONE;

    bool start(RuntimeOptions options = {}, Tick at = Tick{1000}) {
        runtime.reset();
        auto manual = std::make_unique<ManualClock>(at);
        clock = manual.get();
        auto created = ThermalRuntime::create(std::move(options), std::move(manual));
        if (!created.has_value()) {
            refused = created.error().code;
            return false;
        }
        runtime = std::move(created.value());
        return true;
    }

    bool start_durable(const Scratch& scratch, Tick at = Tick{1000}) {
        RuntimeOptions options;
        options.store_path = scratch.file("plane.state");
        return start(options, at);
    }

    /// Policy, a cool measurement and limits for every scope, and the statement that no interlock
    /// is asserted. The facility is Normal afterwards.
    bool commission(const std::vector<ScopeRef>& scopes = {kHall},
                    ThermalPolicy policy = ThermalPolicy::baseline(PolicyId{1}, PolicyGeneration{1})) {
        if (!runtime->install_policy(policy, PolicyGeneration{}).ok()) {
            return false;
        }
        for (const ScopeRef& scope : scopes) {
            if (!observe(scope, 30000) || !runtime->publish_limits(usual_limits(scope)).ok()) {
                return false;
            }
        }
        return runtime->declare_interlock_baseline(runtime->topology_generation(), {}).ok();
    }

    /// The sensor of a scope has the number of its zone, unless another one is named.
    bool observe(ScopeRef scope, std::int32_t milli_celsius, std::uint64_t sensor = 0) {
        ++sequence;
        const SensorRef reference{sensor == 0 ? scope.zone.value : sensor};
        return runtime
            ->ingest(make_batch(runtime->evidence_generation(), runtime->topology_generation(),
                                {make_observation(scope, reference, clock->peek(), milli_celsius,
                                                  ObservationSequence{sequence},
                                                  runtime->evidence_generation())}))
            .has_value();
    }

    bool fault(ScopeRef scope, std::uint64_t sensor) {
        ++sequence;
        TemperatureObservation broken =
            make_observation(scope, SensorRef{sensor}, clock->peek(), 0, ObservationSequence{sequence},
                             runtime->evidence_generation());
        broken.quality = ObservationQuality::Unavailable;
        broken.reason = EvidenceReason::SensorFaulted;
        return runtime
            ->ingest(make_batch(runtime->evidence_generation(), runtime->topology_generation(), {broken}))
            .has_value();
    }

    AuthorityAttempt attempt(AttemptKind kind) {
        ++request;
        return make_attempt(*runtime, RequestId{request}, AttemptId{request},
                            "request-" + std::to_string(request), kind);
    }

    AuthorityAttempt derate(std::uint32_t basis_points) {
        AuthorityAttempt out = attempt(AttemptKind::RequestDerate);
        out.requested_derate = BasisPoints::from_value_unchecked(basis_points);
        return out;
    }

    Interlock interlock(std::uint64_t id, InterlockClass klass,
                        InterlockState state = InterlockState::Asserted) const {
        Interlock out;
        out.id = InterlockId{id};
        out.klass = klass;
        out.state = state;
        out.topology_generation = runtime->topology_generation();
        out.observed_at = clock->peek();
        out.source = "bms";
        return out;
    }

    std::size_t transitions() const {
        std::size_t count = 0;
        for (const AuditRecord& record : runtime->audit_tail(512)) {
            count += record.kind == AuditKind::ModeTransition ? 1U : 0U;
        }
        return count;
    }
};

/// Puts a directory in the place of the slot the next commit replaces, so that the commit fails at
/// once. The earlier content of the slot comes back at the end.
class BlockedStore {
public:
    BlockedStore(const Scratch& scratch, const ThermalRuntime& runtime) {
        // The first commit goes into slot 0, the following ones take turns.
        const std::uint64_t slot = runtime.commit_sequence().value % 2U;
        path_ = from_utf8(scratch.file("plane.state." + std::to_string(slot) + ".tcpslot"));
        aside_ = path_;
        aside_ += ".aside";
        std::error_code ignored;
        std::filesystem::rename(path_, aside_, ignored);
        std::filesystem::create_directory(path_);
    }
    ~BlockedStore() {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
        std::filesystem::rename(aside_, path_, ignored);
    }
    BlockedStore(const BlockedStore&) = delete;
    BlockedStore& operator=(const BlockedStore&) = delete;

private:
    std::filesystem::path path_;
    std::filesystem::path aside_;
};

}  // namespace tcptest

#endif  // THERMAL_CONTROL_PLANE_TESTS_CONTRACT_PLANT_HPP
