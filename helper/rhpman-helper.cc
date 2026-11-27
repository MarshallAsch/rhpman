/// \file rhpman-helper.cc
/// \author Keefer Rourke <krourke@uoguelph.ca>
/// \author Marshall Asch <masch@uoguelph.ca>
///
/// Copyright (c) 2020 by Keefer Rourke <krourke@uoguelph.ca>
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

#include <algorithm>
#include <map>

#include "ns3/application-container.h"
#include "ns3/application.h"
#include "ns3/applications-module.h"
#include "ns3/attribute.h"
#include "ns3/core-module.h"
#include "ns3/double.h"
#include "ns3/enum.h"
#include "ns3/generic-battery-model-helper.h"
#include "ns3/node-container.h"
#include "ns3/object-base.h"
#include "ns3/object-factory.h"
#include "ns3/pointer.h"
#include "ns3/udp-socket-factory.h"

#include "../model/logging.h"
#include "../model/nsutil.h"
#include "../model/util.h"
#include "rhpman-helper.h"

namespace rhpman {

using namespace ns3;

void RhpmanAppHelper::SetAttribute(std::string name, const AttributeValue& value) {
  m_factory.Set(name, value);
}

ApplicationContainer RhpmanAppHelper::Install(NodeContainer nodes) {
  ApplicationContainer apps;
  for (size_t i = 0; i < nodes.GetN(); i++) {
    apps.Add(createAndInstallApp(nodes.Get(i)));
  }
  return apps;
}

ApplicationContainer RhpmanAppHelper::Install(Ptr<Node> node) const {
  ApplicationContainer apps;
  apps.Add(createAndInstallApp(node));
  return apps;
}

Ptr<Application> RhpmanAppHelper::createAndInstallApp(Ptr<Node> node) const {
  Ptr<Application> app = m_factory.Create<Application>();
  node->AddApplication(app);
  return app;
}

energy::EnergySourceContainer InstallLiIonEnergySource(NodeContainer nodes) {
  // Set the preset values on the helper and install through the base
  // EnergySourceHelper::Install, which (unlike the preset overload) aggregates
  // the EnergySourceContainer to each node.
  const auto& preset = energy::g_batteryPreset[energy::PANASONIC_CGR18650DA_LION];
  GenericBatteryModelHelper batteryHelper;
  batteryHelper.Set("FullVoltage", DoubleValue(preset.vFull));
  batteryHelper.Set("MaxCapacity", DoubleValue(preset.qMax));
  batteryHelper.Set("NominalVoltage", DoubleValue(preset.vNom));
  batteryHelper.Set("NominalCapacity", DoubleValue(preset.qNom));
  batteryHelper.Set("ExponentialVoltage", DoubleValue(preset.vExp));
  batteryHelper.Set("ExponentialCapacity", DoubleValue(preset.qExp));
  batteryHelper.Set("InternalResistance", DoubleValue(preset.internalResistance));
  batteryHelper.Set("TypicalDischargeCurrent", DoubleValue(preset.typicalCurrent));
  batteryHelper.Set("CutoffVoltage", DoubleValue(preset.cuttoffVoltage));
  batteryHelper.Set("BatteryType", EnumValue(preset.batteryType));
  return batteryHelper.EnergySourceHelper::Install(nodes);
}

}  // namespace rhpman
