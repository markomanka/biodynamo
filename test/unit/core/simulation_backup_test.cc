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

// Modified in the BioDynaMo skunkworks fork by markomanka, 2026
// (https://github.com/markomanka/biodynamo); see its git history.

#include "core/simulation_backup.h"

#include <signal.h>
#include <sys/resource.h>
#include <filesystem>
#include <string>
#include "core/agent/cell.h"
#include "core/resource_manager.h"
#include "core/util/io.h"
#include "gtest/gtest.h"
#include "unit/test_util/test_util.h"

#define ROOTFILE "bdmFile.root"

#ifdef USE_DICT

namespace bdm {

class SimulationBackupTest : public ::testing::Test {};
using SimulationBackupDeathTest = SimulationBackupTest;

TEST(SimulationBackupDeathTest, GetSimulationStepsFromBackup) {
  ASSERT_DEATH(
      {
        SimulationBackup backup("", "");
        backup.GetSimulationStepsFromBackup();
      },
      ".*Requested to restore data, but no restore file given..*");
}

TEST(SimulationBackupTest, GetSimulationStepsFromBackup) {
  remove(ROOTFILE);

  IntegralTypeWrapper<size_t> wrapper(26);
  WritePersistentObject(ROOTFILE, "completed_simulation_steps", wrapper,
                        "recreate");

  SimulationBackup backup("", ROOTFILE);
  auto iteration = backup.GetSimulationStepsFromBackup();

  EXPECT_EQ(26u, iteration);

  remove(ROOTFILE);
}

TEST(SimulationBackupDeathTest, BackupNoBackupFileSpecified) {
  ASSERT_DEATH(
      {
        size_t iterations = 1;
        SimulationBackup backup("", "");
        backup.Backup(iterations);
      },
      ".*Requested to backup data, but no backup file given..*");
}

TEST(SimulationBackupTest, Backup) {
  remove(ROOTFILE);
  Simulation simulation(TEST_NAME);
  auto* rm = simulation.GetResourceManager();

  rm->AddAgent(new Cell());
  size_t iterations = 26;

  SimulationBackup backup(ROOTFILE, "");
  backup.Backup(iterations);

  ASSERT_TRUE(FileExists(ROOTFILE));

  TFileRaii file(TFile::Open(ROOTFILE));

  // RuntimeVariables
  RuntimeVariables* restored_rv;
  file.Get()->GetObject(SimulationBackup::kRuntimeVariableName.c_str(),
                        restored_rv);
  RuntimeVariables this_system;
  EXPECT_EQ(this_system, *restored_rv);

  // iterations
  IntegralTypeWrapper<size_t>* wrapper = nullptr;
  file.Get()->GetObject(SimulationBackup::kSimulationStepName.c_str(), wrapper);
  EXPECT_EQ(26u, wrapper->Get());

  // Simulation
  Simulation* restored_simulation = nullptr;
  file.Get()->GetObject(SimulationBackup::kSimulationName.c_str(),
                        restored_simulation);
  EXPECT_EQ(1u, restored_simulation->GetResourceManager()->GetNumAgents());
  // Writing and reading Simulation is tested in simulation_test.cc

  remove(ROOTFILE);
}

TEST(SimulationBackupDeathTest, RestoreNoRestoreFileSpecified) {
  ASSERT_DEATH(
      {
        SimulationBackup backup("", "");
        backup.Restore();
      },
      ".*Requested to restore data, but no restore file given..*");
}

TEST(SimulationBackupDeathTest, RestoreFileDoesNotExist) {
  ASSERT_DEATH({ SimulationBackup backup("", "file-does-not-exist.root"); },
               ".*Given restore file does not exist.*");
}

TEST(SimulationBackupTest, BackupAndRestore) {
  remove(ROOTFILE);
  Simulation simulation(TEST_NAME);
  auto* rm = simulation.GetResourceManager();

  rm->AddAgent(new Cell());
  size_t iterations = 26;

  SimulationBackup backup(ROOTFILE, "");
  backup.Backup(iterations);

  // restore
  SimulationBackup restore("", ROOTFILE);
  //   iterations
  auto restored_iterations = restore.GetSimulationStepsFromBackup();
  EXPECT_EQ(26u, restored_iterations);
  restore.Restore();

  //   ResourceManager should not have changed
  EXPECT_EQ(rm, simulation.GetResourceManager());

  //   get new ResourceManager
  rm = simulation.GetResourceManager();
  EXPECT_EQ(1u, rm->GetNumAgents());

  remove(ROOTFILE);
}

/// Limits the size of the files that this process can write, while it exists.
/// A write beyond the limit fails, as on a full disk.
class FileSizeLimit {
 public:
  explicit FileSizeLimit(rlim_t bytes) {
    handler_ = signal(SIGXFSZ, SIG_IGN);
    getrlimit(RLIMIT_FSIZE, &old_);
    rlimit limit = old_;
    limit.rlim_cur = bytes;
    setrlimit(RLIMIT_FSIZE, &limit);
  }
  ~FileSizeLimit() {
    setrlimit(RLIMIT_FSIZE, &old_);
    signal(SIGXFSZ, handler_);
  }

 private:
  rlimit old_;
  void (*handler_)(int);
};

TEST(SimulationBackupTest, FullDiskKeepsPreviousBackup) {
  Simulation simulation(TEST_NAME);
  auto* rm = simulation.GetResourceManager();
  auto* random = simulation.GetRandom();
  for (int i = 0; i < 2000; ++i) {
    rm->AddAgent(new Cell(random->UniformArray<3>(0, 1000)));
  }

  namespace fs = std::filesystem;
  const std::string tmp_file = std::string("tmp_") + ROOTFILE;
  fs::remove(ROOTFILE);
  SimulationBackup backup(ROOTFILE, "");
  ASSERT_TRUE(backup.Backup(1));
  EXPECT_FALSE(fs::exists(tmp_file));

  const auto size = fs::file_size(ROOTFILE);
  for (int percent : {1, 10, 50, 90, 99}) {
    bool saved = true;
    {
      FileSizeLimit limit(size * percent / 100);
      saved = backup.Backup(2);
    }
    EXPECT_FALSE(saved) << percent << "% of the size";
    EXPECT_FALSE(fs::exists(tmp_file)) << percent << "% of the size";
    ASSERT_TRUE(fs::exists(ROOTFILE)) << percent << "% of the size";
    EXPECT_EQ(1u,
              SimulationBackup("", ROOTFILE).GetSimulationStepsFromBackup());
  }

  // once there is room, the same object saves again
  ASSERT_TRUE(backup.Backup(3));
  SimulationBackup restore("", ROOTFILE);
  EXPECT_EQ(3u, restore.GetSimulationStepsFromBackup());
  restore.Restore();
  EXPECT_EQ(2000u, simulation.GetResourceManager()->GetNumAgents());

  fs::remove(ROOTFILE);
}

TEST(SimulationBackupTest, BackupFileInFolder) {
  Simulation simulation(TEST_NAME);
  simulation.GetResourceManager()->AddAgent(new Cell());

  namespace fs = std::filesystem;
  const fs::path folder = "simulation_backup_test_folder";
  fs::remove_all(folder);
  fs::create_directory(folder);
  const std::string file = (folder / ROOTFILE).string();

  SimulationBackup backup(file, "");
  // the second one replaces the first
  for (size_t step : {5u, 6u}) {
    EXPECT_TRUE(backup.Backup(step));
    ASSERT_TRUE(fs::exists(file));
    EXPECT_EQ(step, SimulationBackup("", file).GetSimulationStepsFromBackup());
  }
  EXPECT_FALSE(fs::exists(folder / (std::string("tmp_") + ROOTFILE)));

  fs::remove_all(folder);
  // the folder is gone: reported, and the program goes on
  EXPECT_FALSE(backup.Backup(7));
}

TEST(SimulationBackupTest, LeftoverTemporaryFileIsReplaced) {
  Simulation simulation(TEST_NAME);
  simulation.GetResourceManager()->AddAgent(new Cell());

  std::filesystem::remove(ROOTFILE);
  WriteToFile(std::string("tmp_") + ROOTFILE, "left by an interrupted run");
  SimulationBackup backup(ROOTFILE, "");
  EXPECT_TRUE(backup.Backup(8));
  EXPECT_EQ(8u, SimulationBackup("", ROOTFILE).GetSimulationStepsFromBackup());

  std::filesystem::remove(ROOTFILE);
}

TEST(SimulationBackupDeathTest, RestoreFileIsNotABackup) {
  const std::string file = "not_a_backup.root";
  WriteToFile(file, "not a ROOT file");
  ASSERT_DEATH(
      { SimulationBackup("", file).GetSimulationStepsFromBackup(); },
      ".*not_a_backup.root is damaged or incomplete, or is not a backup.*");
  ASSERT_DEATH(
      { SimulationBackup("", file).Restore(); },
      ".*not_a_backup.root is damaged or incomplete, or is not a backup.*");

  // a ROOT file without the simulation
  IntegralTypeWrapper<size_t> wrapper(26);
  WritePersistentObject(file.c_str(), "completed_simulation_steps", wrapper,
                        "recreate");
  ASSERT_DEATH(
      { SimulationBackup("", file).Restore(); },
      ".*not_a_backup.root is damaged or incomplete, or is not a backup.*");

  std::filesystem::remove(file);
}

}  // namespace bdm

#endif  // USE_DICT
