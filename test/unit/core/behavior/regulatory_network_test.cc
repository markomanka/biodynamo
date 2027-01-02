// -----------------------------------------------------------------------------
//
// Copyright (C) 2021 CERN & University of Surrey for the benefit of the
// BioDynaMo collaboration. All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
//
// See the LICENSE file distributed with this work for details.
// See the NOTICE file distributed with this work for additional information
// regarding copyright ownership.
//
// -----------------------------------------------------------------------------
//
// This file: Copyright (C) 2026 markomanka. Written for the BioDynaMo
// skunkworks fork (https://github.com/markomanka/biodynamo) and licensed under
// the Apache License, Version 2.0. The header above is kept because
// BioDynaMo's repository checks require it on every source file.

#ifdef USE_BOOST

#include "core/behavior/regulatory_network.h"
#include <gtest/gtest.h>
#include <cmath>
#include "core/agent/cell.h"
#include "unit/test_util/test_util.h"

namespace bdm {

// Used from a program whose own headers do not include the class: before it was
// in libbiodynamo's dictionary its virtual table was missing there, and such
// a program did not start.
TEST(RegulatoryNetworkTest, Decay) {
  Simulation simulation(TEST_NAME);
  for (auto solver : {ODE_solver::Euler, ODE_solver::RungeKutta}) {
    int printed = 0;
    RegulatoryNetwork network(
        1, 1000, {2, 4}, solver,
        [](const b_vector_t& x, b_vector_t& dxdt, real_t, Agent*) {
          dxdt[0] = -x[0];
          dxdt[1] = -2 * x[1];
        },
        nullptr, [&](const b_vector_t&, real_t, Agent*) { ++printed; });
    Cell cell;
    network.Run(&cell);
    ASSERT_EQ(2u, network.GetSpecies().size());
    EXPECT_NEAR(2 * std::exp(-1.0), network.GetSpecies()[0], 1e-3);
    EXPECT_NEAR(4 * std::exp(-2.0), network.GetSpecies()[1], 2e-3);
    EXPECT_EQ(1, printed);
  }
}

}  // namespace bdm

#endif  // USE_BOOST
