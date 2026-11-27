/// \file rhpman-helper.h
/// \author Keefer Rourke <krourke@uoguelph.ca>
/// \author Marshall Asch <masch@uoguelph.ca>
/// \brief A helper to install the rhpman data replication application on the nodes to run
///        the simulation. This application needs to be installed seperately from the application
///        that will use the storage scheme to store and retrieve information.
///
///     *References*:
///      - K. Shi and H. Chen, "RHPMAN: Replication in highly partitioned mobile
///        ad hoc networks," International Journal of Distributed Sensor Networks
///        Jul. 2014.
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
///
#ifndef __RHPMAN_HELPER_H
#define __RHPMAN_HELPER_H

#include <map>

#include "ns3/application-container.h"
#include "ns3/application.h"
#include "ns3/applications-module.h"
#include "ns3/attribute.h"
#include "ns3/core-module.h"
#include "ns3/energy-source-container.h"
#include "ns3/node-container.h"
#include "ns3/object-base.h"
#include "ns3/object-factory.h"
#include "ns3/socket.h"

#include "ns3/rhpman.h"

namespace rhpman {

using namespace ns3;

/// \brief Helper class to install the RhpmanApplication on a Node containers.
///     This can be configured to assign initial replication roles according to
///     to some random distribution.
///     The defaults of this class as described by Shi and Chen in their paper.
class RhpmanAppHelper {
 public:
  RhpmanAppHelper() { m_factory.SetTypeId(RhpmanApp::GetTypeId()); };

  void SetAttribute(std::string name, const AttributeValue& value);
  void SetDataOwners(uint32_t num);

  /// \brief Configures a RHPMAN application and installs it on each node.
  ApplicationContainer Install(NodeContainer nodes);
  ApplicationContainer Install(Ptr<Node> node) const;
  ApplicationContainer Install(std::string nodeName) const;

 private:
  Ptr<Application> createAndInstallApp(Ptr<Node> node) const;
  ObjectFactory m_factory;
};

/// \brief Installs a Li-ion battery on each node and aggregates the resulting
///     EnergySourceContainer to the node (RhpmanApp looks it up from there).
///     ns-3.46 removed LiIonEnergySource; this uses GenericBatteryModel with the
///     Panasonic CGR18650DA Li-ion preset, the same cell the old model was based on.
energy::EnergySourceContainer InstallLiIonEnergySource(NodeContainer nodes);

};  // namespace rhpman

#endif
