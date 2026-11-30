/// \file body-shadowing-loss-model.cc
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

#include "body-shadowing-loss-model.h"

#include <cmath>
#include <sstream>

#include "ns3/abort.h"
#include "ns3/double.h"
#include "ns3/log.h"
#include "ns3/string.h"

namespace rhpman {

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("BodyShadowingLossModel");
NS_OBJECT_ENSURE_REGISTERED(BodyShadowingLossModel);

TypeId BodyShadowingLossModel::GetTypeId() {
  static TypeId tid =
      TypeId("rhpman::BodyShadowingLossModel")
          .SetParent<PropagationLossModel>()
          .AddConstructor<BodyShadowingLossModel>()
          .AddAttribute(
              "MaxLoss",
              "Loss (dB) of one end when the body is directly between its phone and the other "
              "node; a link loses up to twice this",
              DoubleValue(10.0),
              MakeDoubleAccessor(&BodyShadowingLossModel::m_maxLossDb),
              MakeDoubleChecker<double>(0.0))
          .AddAttribute(
              "MinSpeed",
              "Below this speed (m/s) a node counts as standing still and keeps its last heading",
              DoubleValue(0.05),
              MakeDoubleAccessor(&BodyShadowingLossModel::m_minSpeed),
              MakeDoubleChecker<double>(0.0))
          .AddAttribute(
              "PocketAngles",
              "Comma separated pocket directions in degrees relative to the heading "
              "(counter-clockwise; 0 front, 90 left, -90 right, 180 back), one is drawn per node",
              StringValue("45,-45,135,-135"),
              MakeStringAccessor(
                  &BodyShadowingLossModel::SetPocketAngles,
                  &BodyShadowingLossModel::GetPocketAnglesText),
              MakeStringChecker());
  return tid;
}

BodyShadowingLossModel::BodyShadowingLossModel()
    : m_maxLossDb(10.0), m_minSpeed(0.05), m_random(CreateObject<UniformRandomVariable>()) {}

double BodyShadowingLossModel::EndpointLoss(double theta, double maxLossDb) {
  // fold into [0, pi]
  double a = std::fabs(std::remainder(theta, 2 * M_PI));
  if (a <= M_PI / 2) return 0.0;
  // raised cosine over the shadowed half: 0 at 90 deg, maxLoss at 180 deg
  double x = (a - M_PI / 2) / (M_PI / 2);
  return maxLossDb * 0.5 * (1 - std::cos(M_PI * x));
}

bool BodyShadowingLossModel::ParseAngles(const std::string& text, std::vector<double>& radians) {
  std::vector<double> parsed;
  std::stringstream ss(text);
  std::string item;
  while (std::getline(ss, item, ',')) {
    size_t used = 0;
    double degrees;
    try {
      degrees = std::stod(item, &used);
    } catch (...) {
      return false;
    }
    if (item.find_first_not_of(" \t", used) != std::string::npos || !std::isfinite(degrees)) {
      return false;
    }
    parsed.push_back(degrees * M_PI / 180.0);
  }
  if (parsed.empty()) return false;
  radians = parsed;
  return true;
}

void BodyShadowingLossModel::SetPocketAngles(const std::string& text) {
  if (!ParseAngles(text, m_pocketAngles)) {
    NS_ABORT_MSG("BodyShadowingLossModel: invalid PocketAngles '" << text << "'");
  }
  m_pocketAnglesText = text;
}

std::string BodyShadowingLossModel::GetPocketAnglesText() const { return m_pocketAnglesText; }

void BodyShadowingLossModel::SetOrientation(
    Ptr<const MobilityModel> mobility,
    double heading,
    double pocketAngle) {
  m_orientation[PeekPointer(mobility)] = Orientation{heading, pocketAngle};
}

void BodyShadowingLossModel::DrawOrientation(Ptr<const MobilityModel> mobility) {
  double heading = m_random->GetValue(0, 2 * M_PI);
  auto index = static_cast<size_t>(m_random->GetInteger(0, m_pocketAngles.size() - 1));
  SetOrientation(mobility, heading, m_pocketAngles[index]);
}

BodyShadowingLossModel::Orientation& BodyShadowingLossModel::Lookup(
    Ptr<const MobilityModel> mobility) const {
  auto it = m_orientation.find(PeekPointer(mobility));
  if (it == m_orientation.end()) {
    const_cast<BodyShadowingLossModel*>(this)->DrawOrientation(mobility);
    it = m_orientation.find(PeekPointer(mobility));
  }
  Orientation& o = it->second;
  Vector v = mobility->GetVelocity();
  if (std::hypot(v.x, v.y) > m_minSpeed) {
    o.heading = std::atan2(v.y, v.x);
  }
  return o;
}

double BodyShadowingLossModel::GetHeading(Ptr<const MobilityModel> mobility) const {
  return Lookup(mobility).heading;
}

double BodyShadowingLossModel::GetPocketAngle(Ptr<const MobilityModel> mobility) const {
  return Lookup(mobility).pocketAngle;
}

double BodyShadowingLossModel::EndLoss(
    Ptr<const MobilityModel> self,
    Ptr<const MobilityModel> other) const {
  const Orientation& o = Lookup(self);
  Vector p = self->GetPosition();
  Vector q = other->GetPosition();
  double dx = q.x - p.x;
  double dy = q.y - p.y;
  // co-located nodes have no direction, the body cannot be in between
  if (dx == 0 && dy == 0) return 0.0;
  double towardOther = std::atan2(dy, dx);
  double phoneFacing = o.heading + o.pocketAngle;
  return EndpointLoss(towardOther - phoneFacing, m_maxLossDb);
}

double BodyShadowingLossModel::GetLoss(Ptr<MobilityModel> a, Ptr<MobilityModel> b) const {
  return EndLoss(a, b) + EndLoss(b, a);
}

double BodyShadowingLossModel::DoCalcRxPower(
    double txPowerDbm,
    Ptr<MobilityModel> a,
    Ptr<MobilityModel> b) const {
  return txPowerDbm - GetLoss(a, b);
}

int64_t BodyShadowingLossModel::DoAssignStreams(int64_t stream) {
  m_random->SetStream(stream);
  return 1;
}

}  // namespace rhpman
