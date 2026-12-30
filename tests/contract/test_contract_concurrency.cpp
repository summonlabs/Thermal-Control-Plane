// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include <atomic>
#include <thread>

#include "contract/plant.hpp"
#include "thermal_control_plane/persistence.hpp"

TCPLANE_CASE(concurrency, refused_openers_never_cost_a_commit) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    std::atomic<bool> done{false};
    std::atomic<int> opened{0};
    std::vector<std::thread> openers;
    for (int index = 0; index < 3; ++index) {
        openers.emplace_back([&] {
            while (!done.load()) {
                FileStorageBackend other(scratch.file("plane.state"));
                if (other.open().ok()) {
                    ++opened;
                }
            }
        });
    }
    int failed = 0;
    for (int index = 0; index < 200; ++index) {
        if (!plant.runtime->authorize(plant.derate(3000)).has_value()) {
            ++failed;
        }
    }
    done = true;
    for (std::thread& opener : openers) {
        opener.join();
    }
    TCPLANE_CHECK_EQ(failed, 0);
    TCPLANE_CHECK_EQ(opened.load(), 0);
}
