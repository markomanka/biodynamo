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
// Modified in the BioDynaMo skunkworks fork by markomanka, 2026
// (https://github.com/markomanka/biodynamo); see its git history.

#ifndef UNIT_CORE_SCHEDULER_TEST_H_
#define UNIT_CORE_SCHEDULER_TEST_H_

#include "core/scheduler.h"

#include <gtest/gtest.h>
#include <unistd.h>
#include <chrono>
#include <string>
#include <vector>

#include "core/agent/cell.h"
#include "core/environment/environment.h"
#include "core/simulation_backup.h"
#include "core/util/io.h"
#include "unit/test_util/test_util.h"

#define ROOTFILE "bdmFile.root"

namespace bdm {

class TestSchedulerRestore : public Scheduler {
 public:
  void Execute() override { execute_calls++; }

  unsigned execute_calls = 0;
};

/// Seconds on the scheduler's own clock, as a plain number so that the test
/// classes below need no dictionary for chrono types.
inline double SchedulerClockSeconds() {
  return std::chrono::duration<double>(
             Scheduler::Clock::now().time_since_epoch())
      .count();
}

/// Records, for every step, when it started, when it ended, and whether a
/// backup file was there when it started. `Scheduler::Simulate` calls
/// `Backup()` right after each step, so a file seen at the start of step k
/// was written between the end of step k-1 and the start of step k.
class TestSchedulerBackup : public Scheduler {
 public:
  void Execute() override {
    starts.push_back(SchedulerClockSeconds());
    seen.push_back(FileExists(ROOTFILE) ? 1 : 0);
    if (seen.back()) {
      remove(ROOTFILE);
    }
    usleep(350000);
    ends.push_back(SchedulerClockSeconds());
  }
  std::vector<double> starts;
  std::vector<double> ends;
  std::vector<int> seen;
};

inline void RunRestoreTest() {
  {
    Simulation simulation("SchedulerTest_RunRestoreTest");
    auto* rm = simulation.GetResourceManager();
    remove(ROOTFILE);

    // create backup that will be restored later on
    Cell* cell = new Cell();
    cell->SetDiameter(10);  // important for grid to determine box size
    rm->AddAgent(cell);
    SimulationBackup backup(ROOTFILE, "");
    backup.Backup(149);
    rm->ClearAgents();
    EXPECT_EQ(0u, rm->GetNumAgents());
  }

  // start restore validation
  auto set_param = [](auto* param) { param->restore_file = ROOTFILE; };
  Simulation simulation("SchedulerTest_RunRestoreTest", set_param);
  auto* rm = simulation.GetResourceManager();
  TestSchedulerRestore scheduler;
  // 149 simulation steps have already been calculated. Therefore, this call
  // should be ignored
  scheduler.Simulate(100);
  EXPECT_EQ(0u, scheduler.execute_calls);
  EXPECT_EQ(0u, rm->GetNumAgents());

  // Restore should happen within this call
  scheduler.Simulate(100);
  //   only 51 steps should be simulated
  EXPECT_EQ(51u, scheduler.execute_calls);
  EXPECT_EQ(1u, rm->GetNumAgents());

  // add element to see if if restore happens again
  rm->AddAgent(new Cell());

  // normal simulation - no restore
  scheduler.Simulate(100);
  EXPECT_EQ(151u, scheduler.execute_calls);
  EXPECT_EQ(2u, rm->GetNumAgents());

  remove(ROOTFILE);
}

/// Checks the backup interval as a property of the run, not as a step
/// number: the old version expected the file exactly at step 3, which holds
/// only if 0-300 ms pass between the scheduler's construction (when
/// `Scheduler::last_backup_` is set) and step 0; a slow runner took about
/// 470 ms (run 49009337481, macOS 26, 12 December 2026).
///
/// The test cannot read `last_backup_`, but can bound it: the first one lies
/// between the clock readings taken just before and just after the
/// scheduler is constructed; a later one between the end of the step before
/// the file was seen and the moment it was seen. From that:
///   - no backup sooner than `backup_interval` after the previous one
///     (seen time minus the earliest possible previous backup);
///   - no backup missed: when a step ends at least `backup_interval` after
///     the latest possible previous backup, the next check must see a file;
///   - hence at least one backup, since the run lasts longer than the
///     interval.
inline void RunBackupTest() {
  const double interval = 1;
  auto set_param = [](auto* param) {
    param->backup_file = ROOTFILE;
    param->backup_interval = 1;
  };

  Simulation simulation("SchedulerTest_RunBackupTest", set_param);
  auto* rm = simulation.GetResourceManager();

  remove(ROOTFILE);

  Cell* cell = new Cell();
  cell->SetDiameter(10);  // important for grid to determine box size
  rm->AddAgent(cell);

  const double before_construction = SchedulerClockSeconds();
  TestSchedulerBackup scheduler;
  const double after_construction = SchedulerClockSeconds();

  // one step takes 350 ms: the run lasts longer than the interval
  const unsigned steps = 4;
  scheduler.Simulate(steps);
  ASSERT_EQ(steps, scheduler.starts.size());
  ASSERT_EQ(steps, scheduler.ends.size());
  // the check after the last step
  scheduler.starts.push_back(SchedulerClockSeconds());
  scheduler.seen.push_back(FileExists(ROOTFILE) ? 1 : 0);
  remove(ROOTFILE);

  // nothing is written before the first step
  EXPECT_EQ(0, scheduler.seen[0]);
  // the previous backup (or the construction) lies in [earliest, latest]
  double earliest = before_construction;
  double latest = after_construction;
  unsigned backups = 0;
  for (unsigned k = 1; k <= steps; k++) {
    const double previous_end = scheduler.ends[k - 1];
    const double seen_at = scheduler.starts[k];
    if (scheduler.seen[k]) {
      EXPECT_GE(seen_at - earliest, interval)
          << "backup seen at step " << k << " only " << seen_at - earliest
          << " s after the earliest possible previous one";
      backups++;
      earliest = previous_end;
      latest = seen_at;
    } else {
      EXPECT_LT(previous_end - latest, interval)
          << "no backup after step " << k - 1 << ", which ended "
          << previous_end - latest
          << " s after the latest possible previous one";
    }
  }
  EXPECT_GE(scheduler.ends.back() - after_construction, interval);
  EXPECT_LE(1u, backups);
}

}  // namespace bdm

#endif  // UNIT_CORE_SCHEDULER_TEST_H_
