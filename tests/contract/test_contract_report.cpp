// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/run_program.hpp"
#include "framework.hpp"
#include "support.hpp"

TCPLANE_CASE(report, a_benchmark_runs_where_it_is_started_and_leaves_nothing) {
    const Scratch scratch;
    const Scratch outputs;
    const Finished finished =
        Program(outputs, PROGRAM_TCPLANE_BENCH, {}, Scratch::utf8(scratch.path())).finish();
    TCPLANE_CHECK_EQ(finished.code, 0);
    TCPLANE_CHECK(finished.out.find("durable commit sequence") != std::string::npos);
    TCPLANE_CHECK(scratch.names().empty());
}
