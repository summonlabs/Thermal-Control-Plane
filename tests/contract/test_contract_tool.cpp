// Copyright 2026 Summon Software Labs.
// Licensed under the Apache License, Version 2.0.

#include "contract/plant.hpp"
#include "contract/run_program.hpp"

namespace {

Finished tool(const Scratch& scratch, const std::vector<std::string>& arguments) {
    return Program(scratch, PROGRAM_TCP_CLI, arguments, Scratch::utf8(scratch.path())).finish();
}

bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

}  // namespace

TCPLANE_CASE(tool, a_number_is_a_number_or_nothing_happens) {
    const Scratch scratch;
    for (const std::vector<std::string>& arguments : std::vector<std::vector<std::string>>{
             {"assess", "--temperature", "9x000"},
             {"assess", "--temperature", "hot"},
             {"assess", "--temperature", "5000000"},
             {"assess", "--temperature", ""},
             {"assess", "--zones", "0"},
             {"assess", "--zones", "-3"},
             {"assess", "--zones", "65"},
             {"assess", "--derate", "-1"},
             {"authorize", "--request", "10001"},
             {"authorize", "--request", "4294967296"}}) {
        const Finished finished = tool(scratch, arguments);
        if (finished.code != 64) {
            TCPLANE_FAIL(arguments.at(0) + " " + arguments.at(1) + " '" + arguments.at(2) + "' ended with " +
                         std::to_string(finished.code));
        }
        TCPLANE_CHECK(!contains(finished.out, "mode NORMAL"));
    }
    TCPLANE_CHECK_EQ(tool(scratch, {"assess", "--zones", "64", "--temperature", "91000"}).code, 0);
}

TCPLANE_CASE(tool, an_option_belongs_to_its_command) {
    const Scratch scratch;
    for (const std::vector<std::string>& arguments : std::vector<std::vector<std::string>>{
             {"assess", "--request", "3000"},
             {"assess", "--store", "x"},
             {"authorize", "--derate", "1"},
             {"assess", "--zones", "2", "--zones", "3"},
             {"inspect", "--store"},
             {"verify", "--zones", "2"}}) {
        TCPLANE_CHECK_EQ(tool(scratch, arguments).code, 64);
    }
    const Finished granted =
        tool(scratch, {"authorize", "--zones", "2", "--temperature", "91000", "--request", "3000", "--key", "cli-1"});
    TCPLANE_CHECK_EQ(granted.code, 0);
    TCPLANE_CHECK(contains(granted.out, "granted_derate_bp 3000"));
}

TCPLANE_CASE(tool, an_inspection_of_a_wrong_path_leaves_no_trace) {
    const Scratch scratch;
    const Scratch outputs;
    for (const std::string command : {"inspect", "verify"}) {
        const Finished finished =
            Program(outputs, PROGRAM_TCP_CLI, {command, "--store", scratch.file("no/such/plane.state")},
                    Scratch::utf8(scratch.path()))
                .finish();
        TCPLANE_CHECK_EQ(finished.code, 0);
        TCPLANE_CHECK(contains(finished.out, command == "inspect" ? "present 0" : "resolved 0"));
        TCPLANE_CHECK(scratch.names().empty());
    }
}

TCPLANE_CASE(tool, an_existing_store_is_shown) {
    const Scratch scratch;
    Plant plant;
    TCPLANE_CHECK(plant.start_durable(scratch));
    TCPLANE_CHECK(plant.commission());
    TCPLANE_STATUS_OK(plant.runtime->close());
    const Finished shown = tool(scratch, {"inspect", "--store", scratch.file("plane.state")});
    TCPLANE_CHECK_EQ(shown.code, 0);
    TCPLANE_CHECK(contains(shown.out, "policy_generation 1"));
    TCPLANE_CHECK_EQ(tool(scratch, {"verify", "--store", scratch.file("plane.state")}).code, 0);
}

TCPLANE_CASE(tool, output_that_cannot_be_written_is_a_failure) {
    const Scratch scratch;
    TCPLANE_CHECK_EQ(
        Program(scratch, PROGRAM_TCP_CLI, {"assess"}, Scratch::utf8(scratch.path()), false).finish().code, 2);
}
