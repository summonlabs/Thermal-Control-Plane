// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include <cstddef>
#include <cstdint>
#include <span>

#include "contract/plant.hpp"
#include "thermal_control_plane/persistence.hpp"
#include "thermal_control_plane/wire.hpp"

namespace {

constexpr std::size_t kHeader = 40;

std::string slot_file(const Scratch& scratch, int slot) {
    return scratch.file("plane.state." + std::to_string(slot) + ".tcpslot");
}

void put(std::string& bytes, std::size_t offset, std::uint64_t value, std::size_t width) {
    for (std::size_t index = 0; index < width; ++index) {
        bytes[offset + index] = static_cast<char>((value >> (8 * index)) & 0xFFU);
    }
}

/// Makes both checksums of a changed record right again.
void seal(std::string& bytes) {
    const auto part = [&](std::size_t from, std::size_t length) {
        return wire::crc32c(std::string_view(bytes).substr(from, length));
    };
    put(bytes, 32, part(kHeader, bytes.size() - kHeader), 4);
    put(bytes, 36, part(0, 36), 4);
}

/// A closed store with several generations. Returns the slot of the newest one.
int make_store(const Scratch& scratch) {
    Plant plant;
    if (!plant.start_durable(scratch) || !plant.commission() || !plant.runtime->close().ok()) {
        return -1;
    }
    DurableStore store(std::make_unique<FileStorageBackend>(scratch.file("plane.state")));
    if (!store.open().ok()) {
        return -1;
    }
    const auto loaded = store.load();
    store.close();
    return loaded.has_value() ? static_cast<int>(loaded.value().slot) : -1;
}

}  // namespace

TCPLANE_CASE(store, a_refused_opener_leaves_the_running_commit_alone) {
    const Scratch scratch;
    const std::string path = scratch.file("plane.state");
    FileStorageBackend owner(path);
    TCPLANE_STATUS_OK(owner.open());
    TCPLANE_CHECK(put_bytes(slot_file(scratch, 0) + ".tmp", "half a commit"));
    FileStorageBackend second(path);
    TCPLANE_STATUS_ERROR_CODE(second.open(), ErrorCode::STORE_LOCKED);
    TCPLANE_CHECK(file_bytes(slot_file(scratch, 0) + ".tmp") == "half a commit");
    owner.close();
    TCPLANE_PHASE("whoever gets the lock clears it away");
    TCPLANE_STATUS_OK(second.open());
    TCPLANE_CHECK(!std::filesystem::exists(from_utf8(slot_file(scratch, 0) + ".tmp")));
}

TCPLANE_CASE(store, empty_slots_are_a_loss_and_not_a_new_store) {
    const Scratch scratch;
    TCPLANE_CHECK(make_store(scratch) >= 0);
    TCPLANE_CHECK(put_bytes(slot_file(scratch, 0), ""));
    TCPLANE_CHECK(put_bytes(slot_file(scratch, 1), ""));
    Plant plant;
    TCPLANE_CHECK(!plant.start_durable(scratch));
    TCPLANE_CHECK(plant.refused == ErrorCode::STORE_TRUNCATED);
}

TCPLANE_CASE(store, a_slot_that_is_no_record_leaves_the_other_one) {
    for (const std::size_t length : {std::size_t{0}, std::size_t{3000000}}) {
        const Scratch scratch;
        const int newest = make_store(scratch);
        TCPLANE_CHECK(newest >= 0);
        TCPLANE_CHECK(put_bytes(slot_file(scratch, 1 - newest), std::string(length, 'x')));
        Plant plant;
        TCPLANE_CHECK(plant.start_durable(scratch));
        TCPLANE_CHECK_EQ(plant.runtime->policy_generation().value, std::uint64_t{1});
    }
}

TCPLANE_CASE(store, a_generation_of_another_version_is_never_replaced) {
    const Scratch scratch;
    const int newest = make_store(scratch);
    TCPLANE_CHECK(newest >= 0);
    std::string bytes = file_bytes(slot_file(scratch, newest));
    put(bytes, 8, 2, 4);
    seal(bytes);
    TCPLANE_CHECK(put_bytes(slot_file(scratch, newest), bytes));
    Plant plant;
    TCPLANE_CHECK(!plant.start_durable(scratch));
    TCPLANE_CHECK(plant.refused == ErrorCode::STORE_UNSUPPORTED_VERSION);
    TCPLANE_CHECK(file_bytes(slot_file(scratch, newest)) == bytes);
}

TCPLANE_CASE(store, an_intact_generation_that_cannot_be_used_is_not_undone) {
    const Scratch scratch;
    const int newest = make_store(scratch);
    TCPLANE_CHECK(newest >= 0);
    std::string bytes = file_bytes(slot_file(scratch, newest));
    bytes.push_back('\0');
    put(bytes, 24, bytes.size() - kHeader, 8);
    seal(bytes);
    TCPLANE_CHECK(put_bytes(slot_file(scratch, newest), bytes));
    Plant plant;
    TCPLANE_CHECK(!plant.start_durable(scratch));
    TCPLANE_PHASE("a torn write is something else: the generation before it opens");
    TCPLANE_CHECK(put_bytes(slot_file(scratch, newest), bytes.substr(0, bytes.size() / 2)));
    TCPLANE_CHECK(plant.start_durable(scratch));
}

TCPLANE_CASE(store, nothing_is_published_that_no_open_accepts) {
    const Scratch scratch;
    DurableStore store(std::make_unique<FileStorageBackend>(scratch.file("plane.state")));
    TCPLANE_STATUS_OK(store.open());
    TCPLANE_OK(store.load());
    ThermalSnapshot snapshot;
    snapshot.epoch = ControlPlaneEpoch{1};
    snapshot.owner = ProcessIncarnation{1};
    snapshot.revision = StateRevision{1};
    snapshot.topology_generation = TopologyGeneration{1};
    snapshot.evidence_generation = EvidenceGeneration{1};
    TCPLANE_OK(store.commit(snapshot));
    ThermalSnapshot wrong = snapshot;
    wrong.mode.mode = static_cast<ThermalMode>(99);
    TCPLANE_CHECK(!store.commit(wrong).has_value());
    TCPLANE_OK(store.commit(snapshot));
    const auto loaded = store.load();
    TCPLANE_OK(loaded);
    TCPLANE_CHECK_EQ(loaded.value().snapshot.commit_sequence.value, std::uint64_t{2});
}
