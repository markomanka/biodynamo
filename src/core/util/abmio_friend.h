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

#ifndef CORE_UTIL_ABMIO_FRIEND_H_
#define CORE_UTIL_ABMIO_FRIEND_H_

// abm-io (https://github.com/markomanka/abm-io) describes agent and behaviour
// classes through specialisations of abmio::TypeTraits, which its generator
// abm-gen writes from BioDynaMo's headers. They read members that BioDynaMo
// keeps private, so every agent and behaviour class befriends them, through
// BDM_AGENT_HEADER and BDM_BEHAVIOR_HEADER and in Agent and Behavior
// themselves. User models need no change.
//
// Only the template is declared here, as in abm-io's include/abmio/schema.h;
// the two declarations must stay identical. BioDynaMo does not depend on
// abm-io for this: without abm-io the friend declaration has no effect.

namespace abmio {
template <class T>
struct TypeTraits;
}  // namespace abmio

/// Befriends abm-io's type descriptions (see core/util/abmio_friend.h).
#define BDM_ABMIO_FRIEND \
  template <class>       \
  friend struct ::abmio::TypeTraits

#endif  // CORE_UTIL_ABMIO_FRIEND_H_
