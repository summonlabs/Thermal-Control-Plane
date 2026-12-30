// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include <random>

#include "contract/plant.hpp"

namespace {

/// What the runtime has acknowledged, as its caller sees it.
struct Acknowledged {
    StateRevision revision{};
    ThermalMode mode = ThermalMode::Normal;
    ThermalMode administrative = ThermalMode::Normal;
    std::vector<std::uint64_t> directives;
    std::size_t notices = 0;

    static Acknowledged of(const ThermalRuntime& runtime) {
        Acknowledged out;
        out.revision = runtime.revision();
        out.mode = runtime.mode();
        out.administrative = runtime.administrative_mode();
        for (const DeratingDirective& directive : runtime.directive_tail(1000)) {
            out.directives.push_back(directive.id.value);
        }
        out.notices = runtime.outbound_size();
        return out;
    }
    bool same_authority(const Acknowledged& other) const {
        return revision == other.revision && mode == other.mode && administrative == other.administrative &&
               directives == other.directives;
    }
};

struct Session {
    const Scratch& scratch;
    std::mt19937_64 random;
    Plant plant;
    Acknowledged known;
    std::uint64_t limits_generation = 1;

    std::uint64_t pick(std::uint64_t count) { return random() % count; }

    bool publish() {
        ++limits_generation;
        for (const ScopeRef& scope : {kHall, kAnnex}) {
            ThermalLimitSet limits = usual_limits(scope);
            limits.generation = LimitGeneration{limits_generation};
            if (!plant.runtime->publish_limits(limits).ok()) {
                return false;
            }
        }
        return true;
    }

    /// One operation that always commits. True when the runtime accepted it.
    bool operate() {
        switch (pick(7)) {
            case 0:
            case 1:
            case 2:
                return plant.observe(pick(2) == 0 ? kHall : kAnnex,
                                     static_cast<std::int32_t>(20000 + pick(90) * 1000));
            case 3: return plant.runtime->authorize(plant.derate(3000)).has_value();
            case 4: return plant.runtime->authorize(plant.attempt(AttemptKind::RequestCoordination)).has_value();
            case 5: {
                const Status status = plant.runtime->apply_interlock(plant.interlock(
                    1 + pick(2), pick(2) == 0 ? InterlockClass::Safety : InterlockClass::Maintenance,
                    pick(2) == 0 ? InterlockState::Asserted : InterlockState::Cleared));
                // A clear of something unknown or a changed class is refused without a commit.
                return status.ok() || status.code() != ErrorCode::STORE_IO;
            }
            default:
                return plant.runtime
                    ->set_administrative_mode(pick(3) == 0 ? ThermalMode::Maintenance : ThermalMode::Normal, false,
                                              plant.runtime->binding().value())
                    .ok();
        }
    }
};

}  // namespace

TCPLANE_CASE(model, failures_and_restarts_never_change_what_was_acknowledged) {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        const Scratch scratch;
        Session session{scratch, std::mt19937_64(seed), {}, {}};
        Plant& plant = session.plant;
        TCPLANE_CHECK(plant.start_durable(scratch));
        TCPLANE_CHECK(plant.commission({kHall, kAnnex}));
        session.known = Acknowledged::of(*plant.runtime);
        for (int step = 0; step < 120; ++step) {
            const std::string where = "seed " + std::to_string(seed) + " step " + std::to_string(step);
            plant.clock->advance(session.pick(4) == 0 ? 3000 : 200);
            const std::uint64_t choice = session.pick(12);
            if (choice == 0) {
                TCPLANE_PHASE("a commit fails");
                bool refused = false;
                {
                    const BlockedStore blocked(scratch, *plant.runtime);
                    refused = !plant.observe(kHall, static_cast<std::int32_t>(20000 + session.pick(90) * 1000));
                }
                if (!refused || plant.runtime->authorize(plant.derate(3000)).has_value()) {
                    TCPLANE_FAIL("a faulted runtime went on at " + where);
                }
                TCPLANE_OK(plant.runtime->recover());
                const Acknowledged now = Acknowledged::of(*plant.runtime);
                if (!now.same_authority(session.known) || now.notices != session.known.notices) {
                    TCPLANE_FAIL("the recovery changed acknowledged authority at " + where);
                }
            } else if (choice == 1) {
                TCPLANE_PHASE("the process ends and starts again");
                const Tick at = plant.clock->peek();
                plant.runtime.reset();
                TCPLANE_CHECK(plant.start_durable(scratch, at));
                if (!Acknowledged::of(*plant.runtime).same_authority(session.known)) {
                    TCPLANE_FAIL("the restart changed acknowledged authority at " + where);
                }
                TCPLANE_CHECK(session.publish());
            } else {
                const ThermalMode before = plant.runtime->mode();
                const std::uint64_t audited = plant.runtime->audit_tail(1).at(0).sequence;
                if (!session.operate()) {
                    TCPLANE_FAIL("an operation failed at " + where);
                }
                bool recorded = false;
                for (const AuditRecord& record : plant.runtime->audit_tail(16)) {
                    recorded = recorded || (record.sequence > audited && record.kind == AuditKind::ModeTransition &&
                                            record.mode == plant.runtime->mode());
                }
                if (plant.runtime->mode() != before && !recorded) {
                    TCPLANE_FAIL("a mode change left no record at " + where);
                }
                if (session.pick(6) == 0) {
                    static_cast<void>(plant.runtime->drain_outbound());
                }
            }
            session.known = Acknowledged::of(*plant.runtime);
        }
    }
}
