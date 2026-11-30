/// \file phone-energy-helper.h
/// \author Marshall Asch <masch@uoguelph.ca>
/// \brief Installs a smartphone fleet (batteries, Wi-Fi currents, screen use and
///     recharging) from a device profile configuration (--energyModel=phone).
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

#ifndef __RHPMAN_PHONE_ENERGY_HELPER_H
#define __RHPMAN_PHONE_ENERGY_HELPER_H

#include <vector>

#include "ns3/energy-source-container.h"
#include "ns3/event-id.h"
#include "ns3/generic-battery-model.h"
#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/object.h"
#include "ns3/random-variable-stream.h"
#include "ns3/simple-device-energy-model.h"

#include "ns3/device-profiles.h"
#include "ns3/home-charging-mobility-model.h"

namespace rhpman {

using namespace ns3;

/// \brief Screen / background use: alternating on and off sessions with
///     exponential lengths, drawn through a SimpleDeviceEnergyModel.
class PhoneUsageProcess : public Object {
 public:
  static TypeId GetTypeId();

  void Setup(
      const UsageConfig& config,
      Ptr<energy::EnergySource> source,
      Ptr<energy::SimpleDeviceEnergyModel> model);
  /// \brief Starts on with the stationary probability of being on.
  void Start();
  bool IsOn() const { return m_on; }

 private:
  void DoDispose() override;
  void Switch(bool on);

  UsageConfig m_config;
  Ptr<energy::EnergySource> m_source;
  Ptr<energy::SimpleDeviceEnergyModel> m_model;
  Ptr<UniformRandomVariable> m_start;
  Ptr<ExponentialRandomVariable> m_onTime;
  Ptr<ExponentialRandomVariable> m_offTime;
  EventId m_event;
  bool m_on = false;
};

/// \brief Sends the node home once its battery drops below the go home level,
///     charges it there (negative current through a SimpleDeviceEnergyModel,
///     which GenericBatteryModel integrates as charge) and lets it move on
///     once the stop level is reached.
class PhoneCharger : public Object {
 public:
  enum class State { IDLE, GOING_HOME, CHARGING };

  static TypeId GetTypeId();

  /// \param mobility nullptr disables charging (e.g. ns-2 traces).
  void Setup(
      const ChargingConfig& config,
      double goHomeSoc,
      double stopSoc,
      Ptr<energy::GenericBatteryModel> battery,
      Ptr<energy::SimpleDeviceEnergyModel> charger,
      Ptr<HomeChargingMobilityModel> mobility);
  void Start();

  State GetState() const { return m_state; }
  double GetGoHomeSoc() const { return m_goHomeSoc; }
  double GetStopSoc() const { return m_stopSoc; }
  /// \brief The state of charge (0-1) after bringing the battery up to date.
  double GetStateOfCharge() const;
  /// \brief The current fed into the battery at the given state of charge.
  double ChargeCurrent(double soc) const;

 private:
  void DoDispose() override;
  void Check();
  void Arrived();
  void SetChargeCurrent(double current);

  ChargingConfig m_config;
  double m_goHomeSoc = 0;
  double m_stopSoc = 1;
  Ptr<energy::GenericBatteryModel> m_battery;
  Ptr<energy::SimpleDeviceEnergyModel> m_charger;
  Ptr<HomeChargingMobilityModel> m_mobility;
  State m_state = State::IDLE;
  Time m_chargeStart;
  EventId m_event;
};

/// \brief What was drawn for one device.
struct PhoneDevice {
  size_t profile;
  double capacityFactor;
  double resistanceFactor;
  double initialCharge;
  Ptr<energy::GenericBatteryModel> battery;
  Ptr<PhoneCharger> charger;  // nullptr when the profile does not charge
};

class PhoneEnergyHelper {
 public:
  explicit PhoneEnergyHelper(const DeviceProfilesConfig& config);

  /// \brief Installs a battery, a WifiRadioEnergyModel for the device, the
  ///     usage process and the charger on every node. The node's
  ///     HomeChargingMobilityModel (if any) is used for going home.
  /// \param devices devices.Get(i) is the wifi device of nodes.Get(i).
  energy::EnergySourceContainer Install(NodeContainer nodes, NetDeviceContainer devices);

  const std::vector<PhoneDevice>& GetDevices() const { return m_devices; }

 private:
  DeviceProfilesConfig m_config;
  Ptr<UniformRandomVariable> m_random;
  std::vector<PhoneDevice> m_devices;
};

}  // namespace rhpman

#endif
