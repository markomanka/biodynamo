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

// The agents of a small simulation, written to a file through abm-io and read
// into a new simulation, are the same in every described field, bit for bit.
// Without the scheduler, and without the rest of a simulation's state:
// substances, the identifier generator, random numbers. Resuming a run comes
// later (SKUNKWORKS.md, step 3, item 4).
//
// The values are compared here, member by member, and not by abm-io. That the
// descriptions leave nothing out is checked against ROOT's dictionary, which
// is what BioDynaMo's present backup stores.

#include <TClass.h>
#include <TDataMember.h>
#include <gtest/gtest.h>
#include <unistd.h>
#include <cstring>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
#include "abmio/checkpoint.h"
#include "abmio/visit.h"
#include "abmio_descriptions.h"
#include "core/model_initializer.h"
#include "neuroscience/neuroscience.h"
#include "unit/test_util/test_util.h"

namespace bdm {
namespace {

using neuroscience::NeuriteElement;
using neuroscience::NeuronSoma;
using AgentTypes = std::tuple<Cell, SphericalAgent, NeuronSoma, NeuriteElement>;
using BehaviorTypes = abmio::TypeTraits<Behavior>::Subtypes;

/// The names of the fields that differ, as "bdm::Cell.diameter".
using Names = std::set<std::string>;

template <class T>
void Compare(T& a, T& b, Names* out);

template <class T>
bool Same(AgentPointer<T>& a, AgentPointer<T>& b, Names* out);

// Numbers by their bytes, so that -0.0 is not 0.0 and a NaN is itself.
template <class M>
bool Same(M& a, M& b, Names* out) {
  if constexpr (std::is_arithmetic_v<M> || std::is_enum_v<M>) {
    return std::memcmp(&a, &b, sizeof(M)) == 0;
  } else if constexpr (std::is_pointer_v<M>) {  // a substance
    return (a == nullptr) == (b == nullptr) &&
           (a == nullptr || a->GetContinuumId() == b->GetContinuumId());
  } else {  // containers of numbers or of agent pointers, by position
    if (a.size() != b.size()) {
      return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
      if (!Same(a[i], b[i], out)) {
        return false;
      }
    }
    return true;
  }
}

bool Same(AgentUid& a, AgentUid& b, Names* /*out*/) { return a == b; }

template <class T>
bool Same(AgentPointer<T>& a, AgentPointer<T>& b, Names* /*out*/) {
  return a.GetUidAsUint64() == b.GetUidAsUint64();
}

bool Same(std::unordered_map<AgentUid, Real3>& a,
          std::unordered_map<AgentUid, Real3>& b, Names* out) {
  if (a.size() != b.size()) {
    return false;
  }
  for (auto& el : a) {
    auto it = b.find(el.first);
    if (it == b.end() || !Same(el.second, it->second, out)) {
      return false;
    }
  }
  return true;
}

template <size_t... I>
void CompareBehavior(Behavior* a, Behavior* b, Names* out,
                     std::index_sequence<I...>) {
  auto compare_if = [&](auto* type) {
    using S = std::remove_pointer_t<decltype(type)>;
    if (typeid(*a) == typeid(S)) {
      Compare(*static_cast<S*>(a), *static_cast<S*>(b), out);
    }
  };
  (compare_if(static_cast<std::tuple_element_t<I, BehaviorTypes>*>(nullptr)),
   ...);
}

/// Each behavior's own fields are added to `out` under their own names.
bool Same(InlineVector<Behavior*, 2>& a, InlineVector<Behavior*, 2>& b,
          Names* out) {
  if (a.size() != b.size()) {
    return false;
  }
  bool same = true;
  for (size_t i = 0; i < a.size(); ++i) {
    if (typeid(*a[i]) != typeid(*b[i])) {
      same = false;
      continue;
    }
    CompareBehavior(
        a[i], b[i], out,
        std::make_index_sequence<std::tuple_size_v<BehaviorTypes>>());
  }
  return same;
}

/// abm-io's visitor protocol: called with every described member of T.
template <class T>
struct Comparer {
  T& a;
  T& b;
  Names* out;
  template <class M, class C>
  void operator()(const abmio::Field& field, M C::*member) {
    if (!Same(a.*member, b.*member, out)) {
      out->insert(std::string(abmio::TypeTraits<T>::kName) + "." +
                  std::string(field.name));
    }
  }
};

template <class T>
void Compare(T& a, T& b, Names* out) {
  using Base = typename abmio::TypeTraits<T>::Base;
  if constexpr (!std::is_void_v<Base>) {
    Compare<Base>(a, b, out);
  }
  Comparer<T> comparer{a, b, out};
  abmio::TypeTraits<T>::Visit(comparer);
}

/// Gives every described number of an object a value of its own, for members
/// that a short run leaves at their defaults and that have no setter.
struct Numberer {
  int next = 1;
  template <class M>
  void Set(M* value) {
    if constexpr (std::is_same_v<M, bool>) {
      *value = !*value;
    } else if constexpr (std::is_arithmetic_v<M>) {
      *value = static_cast<M>(next++ + 1.0 / 3);
    } else if constexpr (std::is_same_v<M, Real3>) {
      for (auto& el : *value) {
        Set(&el);
      }
    }
  }
  template <class M>
  void operator()(const abmio::Field&, M& member) {
    Set(&member);
  }
};

/// The agents of exactly type T, in the order of the resource manager.
template <class T>
std::vector<T*> AgentsOf(Simulation* sim) {
  std::vector<T*> agents;
  sim->GetResourceManager()->ForEachAgent([&](Agent* agent) {
    if (typeid(*agent) == typeid(T)) {
      agents.push_back(static_cast<T*>(agent));
    }
  });
  return agents;
}

/// Calls f with a null pointer to each class of agents.
template <class F, class... T>
void ForEachType(F&& f, std::tuple<T...>* /*types*/) {
  (f(static_cast<T*>(nullptr)), ...);
}

template <class F>
void ForEachAgentType(F&& f) {
  ForEachType(f, static_cast<AgentTypes*>(nullptr));
}

void RemoveItself(Agent* agent) { agent->RemoveFromSimulation(); }

/// Cells that grow, divide, secrete and follow a gradient, one of which is
/// removed so that its identifier is used again; spheres; and a neuron.
void Populate(Simulation* sim) {
  auto* rm = sim->GetResourceManager();
  auto* grid = rm->GetDiffusionGrid("substance");
  for (int i = 0; i < 8; ++i) {
    auto* cell = new Cell(Real3{20.0 * i, 5.0 + i, -10.0 / (i + 3)});
    cell->SetDiameter(9 + 0.1 * i);
    cell->SetDensity(1 + 0.01 * i);
    cell->SetAdherence(0.3 + 0.1 * i);
    cell->AddBehavior(new GrowthDivision(9.5, 300 + i));
    cell->AddBehavior(
        new Secretion(grid, 0.25 * (i + 1), InteractionMode::kExponential));
    cell->AddBehavior(new Chemotaxis(grid, 0.125 * i));
    rm->AddAgent(cell);
  }
  auto* genes = new GeneRegulation();
  genes->AddGene([](real_t t, real_t last) { return 0.1 * last; }, 3);
  genes->AddGene([](real_t t, real_t last) { return 0.3; }, 5);
  auto* sphere = new SphericalAgent(Real3{0, 60, 1.0 / 3});
  sphere->SetDiameter(7);
  sphere->AddBehavior(genes);
#ifdef USE_BOOST
  sphere->AddBehavior(new RegulatoryNetwork(
      0.01, 4, {1, 2, 3}, ODE_solver::RungeKutta,
      [](const b_vector_t& x, b_vector_t& dx, real_t, Agent*) {
        for (size_t i = 0; i < x.size(); ++i) {
          dx[i] = -0.1 * x[i];
        }
      },
      nullptr, [](const b_vector_t&, real_t, Agent*) {}));
#endif
  rm->AddAgent(sphere);
  auto* removed = new SphericalAgent(Real3{50, 60, 0});
  removed->AddBehavior(new StatelessBehavior(RemoveItself));
  rm->AddAgent(removed);

  auto* soma = new NeuronSoma(Real3{0, -80, 0});
  soma->SetDiameter(10);
  rm->AddAgent(soma);
  // Not plain pointers: the scheduler may move agents in memory.
  auto up = soma->ExtendNewNeurite({0, 0.1, 1})->GetAgentPtr<NeuriteElement>();
  auto down =
      soma->ExtendNewNeurite({0.1, 0, -1})->GetAgentPtr<NeuriteElement>();
  up->SetAxon(true);
  sim->GetScheduler()->Simulate(1);
  for (int i = 0; i < 12; ++i) {
    up->ElongateTerminalEnd(90, {0, 0.1, 1});
    down->ElongateTerminalEnd(70, {0.1, 0, -1});
    up->RunDiscretization();
    down->RunDiscretization();
    sim->GetScheduler()->Simulate(1);
  }
  down->Bifurcate();
  sim->GetScheduler()->Simulate(3);

  Numberer number;
  ForEachAgentType([&](auto* type) {
    using T = std::remove_pointer_t<decltype(type)>;
    auto* agent = AgentsOf<T>(sim).front();
    abmio::VisitFields<T>(number, *agent, abmio::Role::kCheckpoint);
    for (auto* behavior : agent->GetAllBehaviors()) {
      if (auto* secretion = dynamic_cast<Secretion*>(behavior)) {
        abmio::VisitFields<Secretion>(number, *secretion,
                                      abmio::Role::kCheckpoint);
      }
    }
  });
}

class AbmioRoundTripTest : public ::testing::Test {
 protected:
  void SetUp() override {
    neuroscience::InitModule();
    path_ = (std::filesystem::temp_directory_path() /
             ("bdm-abmio-round-trip-" + std::to_string(getpid()) + ".h5"))
                .string();
    original_ = NewSimulation("original");
    Populate(original_.get());
  }
  void TearDown() override {
    original_->Activate();
    original_.reset();
    std::filesystem::remove(path_);
  }

  static std::unique_ptr<Simulation> NewSimulation(const std::string& name) {
    auto sim = std::make_unique<Simulation>("AbmioRoundTripTest-" + name);
    ModelInitializer::DefineSubstance(0, "substance", 0.4, 0.001, 8);
    return sim;
  }

  /// One table for each class of agents.
  void Write() {
    std::string why;
    abmio::CheckpointWriter writer;
    ASSERT_EQ(abmio::Status::kOk, writer.Open(path_, {}, &why)) << why;
    ForEachAgentType([&](auto* type) {
      using T = std::remove_pointer_t<decltype(type)>;
      auto agents = AgentsOf<T>(original_.get());
      ASSERT_FALSE(agents.empty()) << abmio::TypeTraits<T>::kName;
      auto at = [&](uint64_t i) -> T& { return *agents[i]; };
      ASSERT_EQ(abmio::Status::kOk,
                writer.WriteTable<T>(Table<T>(), agents.size(), at, &why))
          << why;
    });
    ASSERT_EQ(abmio::Status::kOk, writer.Close(&why)) << why;
  }

  /// Reads the agents into `sim`, which must be active and have the substance.
  void Read(Simulation* sim) {
    std::string why;
    abmio::CheckpointReader reader;
    ASSERT_EQ(abmio::Status::kOk, reader.Open(path_, {}, &why)) << why;
    ForEachAgentType([&](auto* type) {
      using T = std::remove_pointer_t<decltype(type)>;
      uint64_t rows = 0;
      ASSERT_EQ(abmio::Status::kOk, reader.Rows<T>(Table<T>(), &rows, &why))
          << why;
      std::vector<T*> agents;
      for (uint64_t i = 0; i < rows; ++i) {
        agents.push_back(new T());
      }
      auto at = [&](uint64_t i) -> T& { return *agents[i]; };
      auto status = reader.ReadTable<T>(Table<T>(), rows, at, &why);
      // Added only now: the identifiers in the file replace those that the
      // constructors gave.
      for (auto* agent : agents) {
        sim->GetResourceManager()->AddAgent(agent);
      }
      ASSERT_EQ(abmio::Status::kOk, status) << why;
    });
  }

  template <class T>
  static std::string Table() {
    return std::string("agents/") + abmio::TypeTraits<T>::kName;
  }

  /// What differs between the agents of two simulations, class by class.
  static Names Differences(Simulation* a, Simulation* b) {
    Names names;
    ForEachAgentType([&](auto* type) {
      using T = std::remove_pointer_t<decltype(type)>;
      auto x = AgentsOf<T>(a);
      auto y = AgentsOf<T>(b);
      if (x.size() != y.size()) {
        names.insert(std::string("number of ") + abmio::TypeTraits<T>::kName);
        return;
      }
      for (size_t i = 0; i < x.size(); ++i) {
        Compare(*x[i], *y[i], &names);
      }
    });
    return names;
  }

  std::string path_;
  std::unique_ptr<Simulation> original_;
};

/// The fields T describes itself, without those of its base classes.
template <class T>
Names FieldNames() {
  Names names;
  for (const auto& field : abmio::Describe<T>().fields) {
    names.insert(std::string(abmio::TypeTraits<T>::kName) + "." +
                 std::string(field.name));
  }
  return names;
}

/// Calls f for every described class: agents, behaviors and their bases.
template <class F>
void ForEachDescribedClass(F&& f) {
  f(static_cast<Agent*>(nullptr));
  ForEachAgentType(f);
  f(static_cast<Behavior*>(nullptr));
  ForEachType(f, static_cast<BehaviorTypes*>(nullptr));
}

/// The fields of `object` that differ from those of a new object of its class.
template <class T>
void CompareWithNew(T* object, Names* names) {
  T fresh;
  Compare(*object, fresh, names);
}

template <size_t... I>
void CompareBehaviorsWithNew(Agent* agent, Names* names,
                             std::index_sequence<I...>) {
  auto compare_if = [&](Behavior* behavior, auto* type) {
    using S = std::remove_pointer_t<decltype(type)>;
    if (typeid(*behavior) == typeid(S)) {
      CompareWithNew(static_cast<S*>(behavior), names);
    }
  };
  for (auto* behavior : agent->GetAllBehaviors()) {
    (compare_if(behavior,
                static_cast<std::tuple_element_t<I, BehaviorTypes>*>(nullptr)),
     ...);
  }
}

}  // namespace

TEST_F(AbmioRoundTripTest, EveryFieldOfEveryAgent) {
  Write();
  auto restored = NewSimulation("restored");
  Read(restored.get());
  EXPECT_GT(original_->GetResourceManager()->GetNumAgents(), 15u);
  EXPECT_EQ(Names(), Differences(original_.get(), restored.get()));

  // The pointers between agents lead to the restored agents.
  auto* rm = restored->GetResourceManager();
  for (auto* soma : AgentsOf<NeuronSoma>(restored.get())) {
    ASSERT_EQ(2u, soma->GetDaughters().size());
    for (auto& neurite : soma->GetDaughters()) {
      EXPECT_EQ(rm->GetAgent(neurite.GetUid()), neurite.Get());
      EXPECT_EQ(soma->GetUid(), neurite->GetMother().GetUid());
    }
  }

  // The comparison finds a changed sign of zero, and a change in a behavior.
  AgentsOf<Cell>(restored.get())[3]->SetTractorForce({0, 0, -0.0});
  for (auto* sphere : AgentsOf<SphericalAgent>(restored.get())) {
    for (auto* behavior : sphere->GetAllBehaviors()) {
      if (auto* genes = dynamic_cast<GeneRegulation*>(behavior)) {
        genes->AddGene(nullptr, 1);
      }
    }
  }
  EXPECT_EQ(
      Names({"bdm::Cell.tractor_force", "bdm::GeneRegulation.concentrations"}),
      Differences(original_.get(), restored.get()));
  restored.reset();
}

// A field that has its default value in every agent would pass the test above
// even if it were lost.
TEST_F(AbmioRoundTripTest, FieldsHaveValuesOfTheirOwn) {
  Names all;
  ForEachDescribedClass([&](auto* type) {
    all.merge(FieldNames<std::remove_pointer_t<decltype(type)>>());
  });
  Names changed;
  ForEachAgentType([&](auto* type) {
    using T = std::remove_pointer_t<decltype(type)>;
    for (auto* agent : AgentsOf<T>(original_.get())) {
      CompareWithNew(agent, &changed);
      CompareBehaviorsWithNew(
          agent, &changed,
          std::make_index_sequence<std::tuple_size_v<BehaviorTypes>>());
    }
  });
  Names unchanged;
  for (auto& name : all) {
    if (changed.count(name) == 0) {
      unchanged.insert(name);
    }
  }
  EXPECT_EQ(Names(), unchanged);
}

#ifdef USE_DICT
// Every member that BioDynaMo's present backup stores is described, but for
// the one that holds code. ROOT also stores, outside the list of members, the
// function pointer of StatelessBehavior, as an address; the descriptions leave
// it out, so a restored one does nothing until the model gives it its function.
TEST(AbmioDescriptionsTest, LeaveOutNoMemberThatRootStores) {
  Names missing;
  ForEachDescribedClass([&](auto* type) {
    using T = std::remove_pointer_t<decltype(type)>;
    const std::string name = abmio::TypeTraits<T>::kName;
    auto described = FieldNames<T>();
    auto* root_class = TClass::GetClass(typeid(T));
    ASSERT_NE(nullptr, root_class) << name;
    for (auto* object : *root_class->GetListOfDataMembers()) {
      auto* member = static_cast<TDataMember*>(object);
      if (!member->IsPersistent() ||
          (member->Property() & (kIsStatic | kIsEnum)) != 0) {
        continue;
      }
      std::string field = name + "." + member->GetName();
      if (field.back() == '_') {
        field.pop_back();
      }
      if (described.count(field) == 0) {
        missing.insert(field);
      }
    }
  });
  EXPECT_EQ(Names({"bdm::GeneRegulation.first_derivatives"}), missing);
}
#endif  // USE_DICT

}  // namespace bdm
