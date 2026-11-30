/// \file body-shadowing-loss-model.h
/// \author Marshall Asch <masch@uoguelph.ca>
/// \brief Directional body shadowing of a phone carried in a pocket.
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

#ifndef __RHPMAN_BODY_SHADOWING_LOSS_MODEL_H
#define __RHPMAN_BODY_SHADOWING_LOSS_MODEL_H

#include <map>
#include <string>
#include <vector>

#include "ns3/mobility-model.h"
#include "ns3/propagation-loss-model.h"
#include "ns3/random-variable-stream.h"

namespace rhpman {

using namespace ns3;

/// \brief Loss caused by the carrier's own body for a phone kept in a pocket.
///
/// Every node has a body heading (the direction of its current velocity, the
/// last known one while it stands still, a random one before it first moves)
/// and a pocket angle: the direction the phone faces relative to the heading,
/// counter-clockwise in radians (0 front pocket, +pi/2 left hip, -pi/2 right
/// hip, pi back pocket). The pocket angle is drawn once per node from
/// PocketAngles and kept for the whole run.
///
/// For a link a -> b each end adds EndpointLoss(theta), theta being the
/// horizontal angle between the phone's outward direction and the direction
/// to the other node: 0 dB while the other node is on the exposed half
/// (theta <= 90 deg), rising as a raised cosine to MaxLoss when the body is
/// directly in between (theta = 180 deg). The total is the sum of both ends,
/// so the loss is the same in both directions for the same geometry.
///
/// It only adds loss; chain it after a path loss model with SetNext.
class BodyShadowingLossModel : public PropagationLossModel {
 public:
  static TypeId GetTypeId();

  BodyShadowingLossModel();

  /// \brief Loss in dB of one end for angle theta (radians, any value) between
  ///     the phone's outward direction and the direction to the other node.
  static double EndpointLoss(double theta, double maxLossDb);

  /// \brief Fixes the body orientation of a node.
  /// \param mobility The node's mobility model.
  /// \param heading Initial heading (radians, counter-clockwise from +x). Used
  ///     until the node is first seen moving.
  /// \param pocketAngle Direction of the phone relative to the heading (radians).
  void SetOrientation(Ptr<const MobilityModel> mobility, double heading, double pocketAngle);

  /// \brief Draws a random initial heading and a pocket angle from
  ///     PocketAngles for the node (nodes not set up this way are drawn the
  ///     first time they are used).
  void DrawOrientation(Ptr<const MobilityModel> mobility);

  /// \brief The current heading of the node (updates it from the velocity).
  double GetHeading(Ptr<const MobilityModel> mobility) const;

  /// \brief The pocket angle of the node.
  double GetPocketAngle(Ptr<const MobilityModel> mobility) const;

  /// \brief The total body loss (dB, >= 0) of the link between a and b.
  double GetLoss(Ptr<MobilityModel> a, Ptr<MobilityModel> b) const;

  /// \brief Parses a comma separated list of angles in degrees.
  /// \return false if the list is empty or an entry is not a number.
  static bool ParseAngles(const std::string& text, std::vector<double>& radians);

 private:
  struct Orientation {
    double heading;
    double pocketAngle;
  };

  double DoCalcRxPower(double txPowerDbm, Ptr<MobilityModel> a, Ptr<MobilityModel> b)
      const override;
  int64_t DoAssignStreams(int64_t stream) override;

  Orientation& Lookup(Ptr<const MobilityModel> mobility) const;
  /// Loss of the end at `self` towards `other`.
  double EndLoss(Ptr<const MobilityModel> self, Ptr<const MobilityModel> other) const;
  void SetPocketAngles(const std::string& text);
  std::string GetPocketAnglesText() const;

  double m_maxLossDb;
  double m_minSpeed;
  std::string m_pocketAnglesText;
  std::vector<double> m_pocketAngles;
  Ptr<UniformRandomVariable> m_random;
  // keyed by the mobility model, the model never outlives the channel
  mutable std::map<const MobilityModel*, Orientation> m_orientation;
};

}  // namespace rhpman

#endif
