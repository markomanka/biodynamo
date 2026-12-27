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

#ifndef CORE_SIMULATION_BACKUP_H_
#define CORE_SIMULATION_BACKUP_H_

#include <functional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/simulation.h"

#include "core/util/io.h"
#include "core/util/log.h"

namespace bdm {

/// SimulationBackup is responsible for backing up and restoring all relevant
/// simulation information.
class SimulationBackup {
 public:
  // object names for root file
  static const std::string kSimulationName;
  static const std::string kSimulationStepName;
  static const std::string kRuntimeVariableName;

  /// If a whole simulation is restored from a ROOT file, the new
  /// ResourceManager is not updated before the end. Consequently, during
  /// restore, a custom streamer cannot access the new RessourceManager.
  /// However, they can delay actions that rely on the new RessourceManager
  /// by registering it to `after_restore_event_` and will be executed
  /// after the restore has been finished and the ResourceManager has been
  /// updated.
  static std::vector<std::function<void()>> after_restore_event_;

  /// If `backup_file` is an empty string no backups will be made
  /// If `restore_file` is an empty string no restore will be made
  SimulationBackup(const std::string& backup_file,
                   const std::string& restore_file);

  /// Writes a backup to a temporary file beside `backup_file`, checks it, and
  /// only then lets it take the place of the previous one. If anything goes
  /// wrong, such as a full disk, the previous backup is left as it was, an
  /// error is printed, and the simulation can go on; the scheduler tries again
  /// after the next `Param::backup_interval`.
  /// \return whether the new backup is in place
  bool Backup(size_t completed_simulation_steps) const;

  /// Stops the program with a message if the file is damaged or incomplete.
  void Restore();

  size_t GetSimulationStepsFromBackup() const;

  bool BackupEnabled() const;

  bool RestoreEnabled() const;

 private:
  bool backup_ = false;
  bool restore_ = true;
  std::string backup_file;
  std::string restore_file;
};

}  // namespace bdm

#endif  // CORE_SIMULATION_BACKUP_H_
