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

// BioDynaMo links an installed abm-io, and the LZ4 and HDF5 that abm-io needs
// work inside BioDynaMo's process, where ROOT and ParaView bring libraries of
// their own. Built only with -Dabmio=ON; what abm-io itself does is tested in
// its own repository.

#include <gtest/gtest.h>
#include <hdf5.h>

#include <cstdint>
#include <cstring>
#include <vector>

#include "abmio/codec.h"
#include "abmio/h5lz4.h"
#include "abmio/status.h"

namespace bdm {

namespace {

// Smooth values, as the coordinates of neighbouring agents are, so that they
// compress.
std::vector<double> MakeColumn(double offset) {
  std::vector<double> column(20000);
  for (size_t i = 0; i < column.size(); ++i) {
    column[i] = offset + static_cast<double>(i / 8);
  }
  return column;
}

const char* Bytes(const std::vector<double>& column) {
  return reinterpret_cast<const char*>(column.data());
}

}  // namespace

TEST(AbmioTest, CodecRoundTrip) {
  auto previous = MakeColumn(0.1);
  auto current = MakeColumn(0.1);
  current[123] = -7.25;
  const uint64_t size = current.size() * sizeof(double);

  auto frame = abmio::EncodeDelta(Bytes(current), size, Bytes(previous), true);
  EXPECT_LT(frame.size(), size / 10);

  std::vector<char> decoded;
  auto status = abmio::DecodeDelta(frame.data(), frame.size(), Bytes(previous),
                                   size, decoded);
  ASSERT_EQ(abmio::Status::kOk, status) << abmio::ToString(status);
  ASSERT_EQ(size, decoded.size());
  EXPECT_EQ(0, std::memcmp(decoded.data(), current.data(), size));

  // A frame cut short is refused, not decoded in part.
  status = abmio::DecodeDelta(frame.data(), frame.size() / 2, Bytes(previous),
                              size, decoded);
  EXPECT_NE(abmio::Status::kOk, status);
}

TEST(AbmioTest, Lz4FilterInHdf5) {
  ASSERT_TRUE(abmio::RegisterLz4Filter());
  ASSERT_TRUE(abmio::Lz4FilterAvailable());

  // A file in memory only: nothing is written to disk.
  hid_t access = H5Pcreate(H5P_FILE_ACCESS);
  ASSERT_GE(H5Pset_fapl_core(access, 1 << 16, false), 0);
  hid_t file =
      H5Fcreate("abmio-link-test.h5", H5F_ACC_TRUNC, H5P_DEFAULT, access);
  ASSERT_GE(file, 0);

  auto written = MakeColumn(0.1);
  hsize_t length = written.size();
  hid_t space = H5Screate_simple(1, &length, nullptr);
  hid_t creation = H5Pcreate(H5P_DATASET_CREATE);
  ASSERT_GE(H5Pset_chunk(creation, 1, &length), 0);
  // Mandatory: without the filter, writing fails instead of storing the values
  // uncompressed.
  ASSERT_GE(H5Pset_filter(creation, abmio::kLz4FilterId, H5Z_FLAG_MANDATORY, 0,
                          nullptr),
            0);
  hid_t dataset = H5Dcreate2(file, "x", H5T_NATIVE_DOUBLE, space, H5P_DEFAULT,
                             creation, H5P_DEFAULT);
  ASSERT_GE(dataset, 0);
  ASSERT_GE(H5Dwrite(dataset, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT,
                     written.data()),
            0);
  // Closed and opened again, so that the values are read from the file's
  // image and not from the chunk still in memory.
  ASSERT_GE(H5Dclose(dataset), 0);
  dataset = H5Dopen2(file, "x", H5P_DEFAULT);
  ASSERT_GE(dataset, 0);
  auto stored = H5Dget_storage_size(dataset);
  EXPECT_GT(stored, 0u);
  EXPECT_LT(stored, written.size() * sizeof(double) / 2);

  std::vector<double> read(written.size());
  ASSERT_GE(H5Dread(dataset, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT,
                    read.data()),
            0);
  EXPECT_EQ(written, read);

  EXPECT_GE(H5Dclose(dataset), 0);
  EXPECT_GE(H5Pclose(creation), 0);
  EXPECT_GE(H5Sclose(space), 0);
  EXPECT_GE(H5Fclose(file), 0);
  EXPECT_GE(H5Pclose(access), 0);
}

}  // namespace bdm
