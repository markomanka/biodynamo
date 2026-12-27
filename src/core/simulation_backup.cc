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

#include <fcntl.h>
#include <unistd.h>
#include <filesystem>
#include <system_error>
#include <utility>

namespace bdm {

namespace {

/// Asks the operating system to put the file on disk. Some file systems report
/// a full disk or quota only now.
bool FlushToDisk(const std::string& file_name) {
  int fd = open(file_name.c_str(), O_RDONLY);
  if (fd < 0) {
    return false;
  }
  bool ok = fsync(fd) == 0;
  return close(fd) == 0 && ok;
}

/// Writes the backup and reads its directory again.
/// \return an empty string, or what went wrong
std::string WriteAndCheck(const std::string& file_name,
                          size_t completed_simulation_steps) {
  {
    // "RECREATE": a file left by a run that was interrupted is not added to
    TFileRaii f(file_name, "RECREATE");
    if (f.Get()->IsZombie()) {
      return "it cannot be created";
    }
    auto* simulation = Simulation::GetActive();
    IntegralTypeWrapper<size_t> wrapper(completed_simulation_steps);
    RuntimeVariables rv;
    // TODO(lukas)  random number generator; all statistics (e.g. Param)
    bool ok =
        f.Get()->WriteObject(simulation,
                             SimulationBackup::kSimulationName.c_str()) > 0 &&
        f.Get()->WriteObject(
            &wrapper, SimulationBackup::kSimulationStepName.c_str()) > 0 &&
        f.Get()->WriteObject(
            &rv, SimulationBackup::kRuntimeVariableName.c_str()) > 0;
    // ROOT writes the file's directory only when it closes the file
    f.Get()->Close();
    if (!ok || f.Get()->TestBit(TFile::kWriteError)) {
      return "writing failed (is the disk full?)";
    }
  }
  if (!FlushToDisk(file_name)) {
    return "it could not be flushed to disk (is the disk full?)";
  }
  TFileRaii f(TFile::Open(file_name.c_str()));
  if (f.Get() == nullptr || f.Get()->TestBit(TFile::kRecovered) ||
      f.Get()->GetKey(SimulationBackup::kSimulationName.c_str()) == nullptr ||
      f.Get()->GetKey(SimulationBackup::kSimulationStepName.c_str()) ==
          nullptr ||
      f.Get()->GetKey(SimulationBackup::kRuntimeVariableName.c_str()) ==
          nullptr) {
    return "it is incomplete";
  }
  return "";
}

}  // namespace

SimulationBackup::SimulationBackup(const std::string& backup_file,
                                   const std::string& restore_file)
    : backup_file(backup_file), restore_file(restore_file) {
  backup_ = true;
  if (backup_file == "") {
    backup_ = false;
    Log::Info("SimulationBackup",
              "No backup file name given. No backups will be made!");
  } else if (backup_file == restore_file) {
    Log::Warning(
        "SimulationBackup",
        "Backup file is identical to restore file. Will be overridden after "
        "restore.");
  }

  if (restore_file == "") {
    restore_ = false;
  } else if (!FileExists(restore_file)) {
    Log::Fatal("SimulationBackup",
               "Given restore file does not exist: ", restore_file);
  }
}

bool SimulationBackup::Backup(size_t completed_simulation_steps) const {
  if (!backup_) {
    Log::Fatal("SimulationBackup",
               "Requested to backup data, but no backup file given.");
  }

  // The temporary file is in the same folder, so that renaming it replaces the
  // last backup in one step.
  std::filesystem::path target(backup_file);
  std::string tmp_file =
      (target.parent_path() / ("tmp_" + target.filename().string())).string();

  auto problem = WriteAndCheck(tmp_file, completed_simulation_steps);
  std::error_code error;
  if (problem.empty()) {
    std::filesystem::rename(tmp_file, target, error);
    if (!error) {
      return true;
    }
    problem = "it cannot be renamed: " + error.message();
  }

  std::filesystem::remove(tmp_file, error);
  Log::Error("SimulationBackup", "No backup was made at step ",
             completed_simulation_steps, ". Temporary file ", tmp_file, ": ",
             problem, ". An earlier backup in ", backup_file,
             ", if there is one, was left as it was.");
  return false;
}

void SimulationBackup::Restore() {
  if (!restore_) {
    Log::Fatal("SimulationBackup",
               "Requested to restore data, but no restore file given.");
  }
  after_restore_event_.clear();

  TFileRaii file(TFile::Open(restore_file.c_str()));
  RuntimeVariables* restored_rv = nullptr;
  Simulation* restored_simulation = nullptr;
  if (file.Get() != nullptr) {
    file.Get()->GetObject(kRuntimeVariableName.c_str(), restored_rv);
    file.Get()->GetObject(kSimulationName.c_str(), restored_simulation);
  }
  if (restored_rv == nullptr || restored_simulation == nullptr) {
    Log::Fatal("SimulationBackup", "The restore file ", restore_file,
               " is damaged or incomplete, or is not a backup.");
    return;
  }
  // check if runtime variables are the same
  if (!(RuntimeVariables() == *restored_rv)) {
    Log::Warning("SimulationBackup",
                 "Restoring simulation executed on a different system!");
  }
  delete restored_rv;
  Simulation::GetActive()->Restore(std::move(*restored_simulation));
  Log::Info("Scheduler", "Restored simulation from ", restore_file);
  delete restored_simulation;

  // call all after restore events
  for (auto&& event : after_restore_event_) {
    event();
  }
  after_restore_event_.clear();
}

size_t SimulationBackup::GetSimulationStepsFromBackup() const {
  if (restore_) {
    IntegralTypeWrapper<size_t>* wrapper = nullptr;
    bdm::GetPersistentObject(restore_file.c_str(), kSimulationStepName.c_str(),
                             wrapper);
    if (wrapper != nullptr) {
      size_t steps = wrapper->Get();
      delete wrapper;
      return steps;
    } else {
      Log::Fatal("SimulationBackup",
                 "Failed to retrieve SimulationSteps. The restore file ",
                 restore_file,
                 " is damaged or incomplete, or is not a backup.");
      return 0;
    }
  } else {
    Log::Fatal("SimulationBackup",
               "Requested to restore data, but no restore file given.");
    return 0;
  }
}

bool SimulationBackup::BackupEnabled() const { return backup_; }

bool SimulationBackup::RestoreEnabled() const { return restore_; }

const std::string SimulationBackup::kSimulationName = "simulation";
const std::string SimulationBackup::kSimulationStepName =
    "completed_simulation_steps";
const std::string SimulationBackup::kRuntimeVariableName = "runtime_variable";

std::vector<std::function<void()>> SimulationBackup::after_restore_event_ = {};

}  // namespace bdm
