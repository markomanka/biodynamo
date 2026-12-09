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

// abm-io's type descriptions read private members: every agent and behaviour
// class befriends abmio::TypeTraits (core/util/abmio_friend.h). This test
// specialises it for a few classes, as abm-gen will, and reads private members
// of each; without the friend declaration it does not compile. When BioDynaMo
// includes the generated descriptions, they replace these specialisations.

#include "core/util/abmio_friend.h"
#include <gtest/gtest.h>
#include "core/agent/agent.h"
#include "core/agent/cell.h"
#include "core/behavior/behavior.h"
#include "core/behavior/growth_division.h"
#include "unit/test_util/test_util.h"

namespace abmio {

// Agent and Behavior befriend it in their own bodies.
template <>
struct TypeTraits<bdm::Agent> {
  static bdm::AgentUid Uid(const bdm::Agent& a) { return a.uid_; }
};

template <>
struct TypeTraits<bdm::Behavior> {
  static bdm::NewAgentEventUid CopyMask(const bdm::Behavior& b) {
    return b.copy_mask_;
  }
};

// Cell through BDM_AGENT_HEADER, GrowthDivision through BDM_BEHAVIOR_HEADER.
template <>
struct TypeTraits<bdm::Cell> {
  static bdm::real_t Diameter(const bdm::Cell& c) { return c.diameter_; }
};

template <>
struct TypeTraits<bdm::GrowthDivision> {
  static bdm::real_t Threshold(const bdm::GrowthDivision& g) {
    return g.threshold_;
  }
};

}  // namespace abmio

namespace bdm {

TEST(AbmioFriendTest, TypeTraitsReadPrivateMembers) {
  Simulation simulation(TEST_NAME);

  Cell cell(12);
  EXPECT_REAL_EQ(12, abmio::TypeTraits<Cell>::Diameter(cell));
  EXPECT_EQ(cell.GetUid(), abmio::TypeTraits<Agent>::Uid(cell));

  GrowthDivision growth(25, 300);
  EXPECT_REAL_EQ(25, abmio::TypeTraits<GrowthDivision>::Threshold(growth));
  growth.AlwaysCopyToNew();
  EXPECT_NE(0u, abmio::TypeTraits<Behavior>::CopyMask(growth));
}

}  // namespace bdm
