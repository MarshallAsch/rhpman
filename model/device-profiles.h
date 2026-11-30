/// \file device-profiles.h
/// \author Marshall Asch <masch@uoguelph.ca>
/// \brief Smartphone fleet configuration for --energyModel=phone.
///
/// Copyright (c) 2021 by Marshall Asch <masch@uoguelph.ca>
/// Permission to use, copy, modify, and/or distribute this software for any
/// purpose with or without fee is hereby granted, provided that the above
/// copyright notice and this permission notice appear in all copies.
///
/// THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH
/// REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY
/// AND FITNESS. IN NO EVENT SHALL ISC BE LIABLE FOR ANY SPECIAL, DIRECT,
/// INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM
/// LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE
/// OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
/// PERFORMANCE OF THIS SOFTWARE.

#ifndef __RHPMAN_DEVICE_PROFILES_H
#define __RHPMAN_DEVICE_PROFILES_H

#include <string>
#include <vector>

#include "ns3/generic-battery-model.h"
#include "ns3/random-variable-stream.h"

namespace rhpman {

using namespace ns3;

/// GenericBatteryModel attribute values.
struct BatteryParameters {
  energy::GenericBatteryType type = energy::LION_LIPO;
  double fullVoltage = 0;
  double maxCapacity = 0;
  double nominalVoltage = 0;
  double nominalCapacity = 0;
  double exponentialVoltage = 0;
  double exponentialCapacity = 0;
  double internalResistance = 0;
  double typicalCurrent = 0;
  double cutoffVoltage = 0;
};

struct UniformRange {
  double min = 0;
  double max = 0;
};

/// WifiRadioEnergyModel currents (A).
struct WifiCurrentsConfig {
  double idle = 0;
  double ccaBusy = 0;
  double rx = 0;
  double tx = 0;
  double switching = 0;
  double sleep = 0;
};

/// On/off screen or background use drawn through a SimpleDeviceEnergyModel.
struct UsageConfig {
  bool enabled = false;
  double meanOnS = 0;
  double meanOffS = 0;
  double onCurrentA = 0;
  double offCurrentA = 0;
};

/// Going home to charge (see device-profiles.proto).
struct ChargingConfig {
  bool enabled = false;
  UniformRange goHomeSoc;
  UniformRange stopSoc;
  double walkSpeed = 0;
  double chargeCurrentA = 0;
  double taperStartSoc = 1;
  double checkIntervalS = 10;
};

struct DeviceProfileConfig {
  std::string name;
  /// share of the fleet, normalised over all profiles
  double weight = 0;
  /// the new (design) cell
  BatteryParameters battery;
  /// remaining share of the design capacity
  UniformRange sohCapacity;
  /// internal resistance relative to the new cell
  UniformRange sohResistance;
  WifiCurrentsConfig wifi;
  UsageConfig usage;
  ChargingConfig charging;
};

struct InitialChargeConfig {
  double fractionHigh = 0;
  UniformRange high;
  UniformRange low;
};

struct DeviceProfilesConfig {
  std::vector<DeviceProfileConfig> profiles;
  InitialChargeConfig initialCharge;
};

/// \brief Parses and validates a device profile file in protobuf text format
///     (model/proto/device-profiles.proto).
/// \param text The file contents.
/// \param config Set when true is returned.
/// \param error Set to a description of the problem when false is returned.
bool ParseDeviceProfiles(const std::string& text, DeviceProfilesConfig& config, std::string& error);

/// \brief Reads a device profile file, see ParseDeviceProfiles.
bool LoadDeviceProfiles(const std::string& path, DeviceProfilesConfig& config, std::string& error);

/// \brief The aged cell: every capacity scaled by capacityFactor and the
///     internal resistance by resistanceFactor.
BatteryParameters ApplyStateOfHealth(
    const BatteryParameters& design,
    double capacityFactor,
    double resistanceFactor);

/// \brief Draws an initial state of charge (fraction of the aged capacity).
double DrawInitialCharge(const InitialChargeConfig& config, Ptr<UniformRandomVariable> random);

/// \brief Draws a profile index with probability proportional to its weight.
size_t DrawProfile(const DeviceProfilesConfig& config, Ptr<UniformRandomVariable> random);

/// \brief Draws a value uniformly in the range (min == max gives that value).
double DrawRange(const UniformRange& range, Ptr<UniformRandomVariable> random);

}  // namespace rhpman

#endif
