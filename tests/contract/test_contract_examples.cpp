// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/run_program.hpp"
#include "framework.hpp"
#include "support.hpp"

TCPLANE_CASE(examples, every_example_runs_and_the_durable_one_runs_again) {
    const Scratch scratch;
    const std::string folder = Scratch::utf8(scratch.path());
    for (const std::string program :
         {PROGRAM_TCPLANE_EXAMPLE_ASSESS_FACILITY, PROGRAM_TCPLANE_EXAMPLE_DERATING_AND_RECOVERY,
          PROGRAM_TCPLANE_EXAMPLE_STALE_EVIDENCE_REFUSAL}) {
        TCPLANE_CHECK_EQ(Program(scratch, program, {}, folder).finish().code, 0);
    }
    for (int round = 0; round < 3; ++round) {
        TCPLANE_CHECK_EQ(Program(scratch, PROGRAM_TCPLANE_EXAMPLE_DURABLE_SESSION, {scratch.file("s.state")}, folder)
                             .finish()
                             .code,
                         0);
    }
}
