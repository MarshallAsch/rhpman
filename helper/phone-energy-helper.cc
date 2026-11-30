/// \file phone-energy-helper.cc
/// \author Marshall Asch <masch@uoguelph.ca>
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

#include "phone-energy-helper.h"

#include <algorithm>

#include "ns3/double.h"
#include "ns3/enum.h"
#include "ns3/generic-battery-model-helper.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include "ns3/wifi-radio-energy-model-helper.h"

#include "ns3/rhpman-stats.h"

namespace rhpman {

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("PhoneEnergyHelper");
NS_OBJECT_ENSURE_REGISTERED(PhoneUsageProcess);
NS_OBJECT_ENSURE_REGISTERED(PhoneCharger);

namespace {

/// Changes the current of a SimpleDeviceEnergyModel. SimpleDeviceEnergyModel
/// stores the new current before it asks the source to update, so the source
/// would bill the whole interval since its last update at the new current;
/// bring the source up to date with the old current first.
void ChangeCurrent(
    Ptr<energy::EnergySource> source,
    Ptr<energy::SimpleDeviceEnergyModel> model,
    double current) {
  source->UpdateEnergySource();
  model->SetCurrentA(current);
}

Ptr<energy::SimpleDeviceEnergyModel> AddSimpleModel(
    Ptr<Node> node,
    Ptr<energy::EnergySource> source) {
  Ptr<energy::SimpleDeviceEnergyModel> model = CreateObject<energy::SimpleDeviceEnergyModel>();
  model->SetNode(node);
  model->SetEnergySource(source);
  source->AppendDeviceEnergyModel(model);
  return model;
}

}  // namespace

// ================================================
//  PhoneUsageProcess
// ================================================

TypeId PhoneUsageProcess::GetTypeId() {
  static TypeId tid = TypeId("rhpman::PhoneUsageProcess").SetParent<Object>();
  return tid;
}

void PhoneUsageProcess::Setup(
    const UsageConfig& config,
    Ptr<energy::EnergySource> source,
    Ptr<energy::SimpleDeviceEnergyModel> model) {
  m_config = config;
  m_source = source;
  m_model = model;
  m_start = CreateObject<UniformRandomVariable>();
  m_onTime = CreateObject<ExponentialRandomVariable>();
  m_onTime->SetAttribute("Mean", DoubleValue(config.meanOnS));
  m_offTime = CreateObject<ExponentialRandomVariable>();
  m_offTime->SetAttribute("Mean", DoubleValue(config.meanOffS));
}

void PhoneUsageProcess::Start() {
  double pOn = m_config.meanOnS / (m_config.meanOnS + m_config.meanOffS);
  // exponential session lengths are memoryless, so starting a fresh session
  // in the stationary state is the steady state of the process
  Switch(m_start->GetValue() < pOn);
}

void PhoneUsageProcess::Switch(bool on) {
  m_on = on;
  ChangeCurrent(m_source, m_model, on ? m_config.onCurrentA : m_config.offCurrentA);
  double duration = on ? m_onTime->GetValue() : m_offTime->GetValue();
  m_event = Simulator::Schedule(Seconds(duration), &PhoneUsageProcess::Switch, this, !on);
}

void PhoneUsageProcess::DoDispose() {
  m_event.Cancel();
  m_source = nullptr;
  m_model = nullptr;
  Object::DoDispose();
}

// ================================================
//  PhoneCharger
// ================================================

TypeId PhoneCharger::GetTypeId() {
  static TypeId tid = TypeId("rhpman::PhoneCharger").SetParent<Object>();
  return tid;
}

void PhoneCharger::Setup(
    const ChargingConfig& config,
    double goHomeSoc,
    double stopSoc,
    Ptr<energy::GenericBatteryModel> battery,
    Ptr<energy::SimpleDeviceEnergyModel> charger,
    Ptr<HomeChargingMobilityModel> mobility) {
  m_config = config;
  m_goHomeSoc = goHomeSoc;
  m_stopSoc = stopSoc;
  m_battery = battery;
  m_charger = charger;
  m_mobility = mobility;
}

void PhoneCharger::Start() {
  if (m_mobility == nullptr) return;
  m_event = Simulator::Schedule(Seconds(m_config.checkIntervalS), &PhoneCharger::Check, this);
}

double PhoneCharger::GetStateOfCharge() const {
  // GenericBatteryModel only integrates the current when it is updated
  m_battery->UpdateEnergySource();
  return m_battery->GetStateOfCharge() / 100.0;
}

double PhoneCharger::ChargeCurrent(double soc) const {
  double current = m_config.chargeCurrentA;
  if (soc > m_config.taperStartSoc && m_config.taperStartSoc < 1) {
    // constant voltage phase: linear taper to 10% of the current at full charge
    double x = (soc - m_config.taperStartSoc) / (1 - m_config.taperStartSoc);
    current *= std::max(0.1, 1 - 0.9 * x);
  }
  return current;
}

void PhoneCharger::SetChargeCurrent(double current) {
  // a charging current is a negative load for the battery
  ChangeCurrent(m_battery, m_charger, -current);
}

void PhoneCharger::Check() {
  double soc = GetStateOfCharge();
  if (m_state == State::IDLE) {
    if (soc < m_goHomeSoc) {
      m_state = State::GOING_HOME;
      Stats().incChargeTrip();
      NS_LOG_DEBUG(
          "node " << m_battery->GetNode()->GetId() << " at " << soc << " goes home at "
                  << Simulator::Now().GetSeconds());
      m_mobility->GoHome(m_config.walkSpeed, MakeCallback(&PhoneCharger::Arrived, this));
      return;
    }
    m_event = Simulator::Schedule(Seconds(m_config.checkIntervalS), &PhoneCharger::Check, this);
  } else if (m_state == State::CHARGING) {
    if (soc >= m_stopSoc) {
      SetChargeCurrent(0);
      Stats().addChargingTime((Simulator::Now() - m_chargeStart).GetSeconds());
      m_state = State::IDLE;
      m_mobility->Resume();
      m_event = Simulator::Schedule(Seconds(m_config.checkIntervalS), &PhoneCharger::Check, this);
      return;
    }
    SetChargeCurrent(ChargeCurrent(soc));
    // short steps so the taper is followed and the stop level is not overshot by much
    m_event = Simulator::Schedule(Seconds(1), &PhoneCharger::Check, this);
  }
}

void PhoneCharger::Arrived() {
  m_state = State::CHARGING;
  m_chargeStart = Simulator::Now();
  SetChargeCurrent(ChargeCurrent(GetStateOfCharge()));
  m_event = Simulator::Schedule(Seconds(1), &PhoneCharger::Check, this);
}

void PhoneCharger::DoDispose() {
  m_event.Cancel();
  m_battery = nullptr;
  m_charger = nullptr;
  m_mobility = nullptr;
  Object::DoDispose();
}

// ================================================
//  PhoneEnergyHelper
// ================================================

PhoneEnergyHelper::PhoneEnergyHelper(const DeviceProfilesConfig& config)
    : m_config(config), m_random(CreateObject<UniformRandomVariable>()) {}

energy::EnergySourceContainer PhoneEnergyHelper::Install(
    NodeContainer nodes,
    NetDeviceContainer devices) {
  NS_ABORT_MSG_IF(nodes.GetN() != devices.GetN(), "one wifi device per node is needed");
  energy::EnergySourceContainer sources;

  for (uint32_t i = 0; i < nodes.GetN(); i++) {
    Ptr<Node> node = nodes.Get(i);
    PhoneDevice device;
    device.profile = DrawProfile(m_config, m_random);
    const DeviceProfileConfig& profile = m_config.profiles[device.profile];
    device.capacityFactor = DrawRange(profile.sohCapacity, m_random);
    device.resistanceFactor = DrawRange(profile.sohResistance, m_random);
    device.initialCharge = DrawInitialCharge(m_config.initialCharge, m_random);

    BatteryParameters cell =
        ApplyStateOfHealth(profile.battery, device.capacityFactor, device.resistanceFactor);
    GenericBatteryModelHelper batteryHelper;
    batteryHelper.Set("FullVoltage", DoubleValue(cell.fullVoltage));
    batteryHelper.Set("MaxCapacity", DoubleValue(cell.maxCapacity));
    batteryHelper.Set("NominalVoltage", DoubleValue(cell.nominalVoltage));
    batteryHelper.Set("NominalCapacity", DoubleValue(cell.nominalCapacity));
    batteryHelper.Set("ExponentialVoltage", DoubleValue(cell.exponentialVoltage));
    batteryHelper.Set("ExponentialCapacity", DoubleValue(cell.exponentialCapacity));
    batteryHelper.Set("InternalResistance", DoubleValue(cell.internalResistance));
    batteryHelper.Set("TypicalDischargeCurrent", DoubleValue(cell.typicalCurrent));
    batteryHelper.Set("CutoffVoltage", DoubleValue(cell.cutoffVoltage));
    batteryHelper.Set("BatteryType", EnumValue(cell.type));
    // the base Install aggregates the EnergySourceContainer to the node (RhpmanApp needs it)
    Ptr<energy::GenericBatteryModel> battery = DynamicCast<energy::GenericBatteryModel>(
        batteryHelper.EnergySourceHelper::Install(node).Get(0));
    // GenericBatteryModel has no initial charge attribute; SetDrainedCapacity
    // sets the coulomb counter directly, so the battery starts at the target
    // state of charge without draining it in simulated time
    battery->SetDrainedCapacity((1 - device.initialCharge) * cell.maxCapacity);
    device.battery = battery;
    sources.Add(battery);

    WifiRadioEnergyModelHelper radioEnergy;
    radioEnergy.Set("IdleCurrentA", DoubleValue(profile.wifi.idle));
    radioEnergy.Set("CcaBusyCurrentA", DoubleValue(profile.wifi.ccaBusy));
    radioEnergy.Set("RxCurrentA", DoubleValue(profile.wifi.rx));
    radioEnergy.Set("TxCurrentA", DoubleValue(profile.wifi.tx));
    radioEnergy.Set("SwitchingCurrentA", DoubleValue(profile.wifi.switching));
    radioEnergy.Set("SleepCurrentA", DoubleValue(profile.wifi.sleep));
    radioEnergy.Install(devices.Get(i), battery);

    if (profile.usage.enabled) {
      Ptr<PhoneUsageProcess> usage = CreateObject<PhoneUsageProcess>();
      usage->Setup(profile.usage, battery, AddSimpleModel(node, battery));
      node->AggregateObject(usage);
      Simulator::ScheduleWithContext(node->GetId(), Seconds(0), &PhoneUsageProcess::Start, usage);
    }

    if (profile.charging.enabled) {
      Ptr<PhoneCharger> charger = CreateObject<PhoneCharger>();
      charger->Setup(
          profile.charging,
          DrawRange(profile.charging.goHomeSoc, m_random),
          DrawRange(profile.charging.stopSoc, m_random),
          battery,
          AddSimpleModel(node, battery),
          node->GetObject<HomeChargingMobilityModel>());
      node->AggregateObject(charger);
      Simulator::ScheduleWithContext(node->GetId(), Seconds(0), &PhoneCharger::Start, charger);
      device.charger = charger;
    }
    m_devices.push_back(device);
  }
  return sources;
}

}  // namespace rhpman
