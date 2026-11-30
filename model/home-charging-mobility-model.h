/// \file home-charging-mobility-model.h
/// \author Marshall Asch <masch@uoguelph.ca>
/// \brief Mobility wrapper that can send a node home (to charge) and hold it there.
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

#ifndef __RHPMAN_HOME_CHARGING_MOBILITY_MODEL_H
#define __RHPMAN_HOME_CHARGING_MOBILITY_MODEL_H

#include "ns3/callback.h"
#include "ns3/event-id.h"
#include "ns3/mobility-model.h"
#include "ns3/nstime.h"

namespace rhpman {

using namespace ns3;

/// \brief Wraps the node's normal mobility model (the inner model, which is
///     not aggregated to the node) and is aggregated in its place, so the PHY,
///     the propagation loss models and anything else that asks the node for its
///     MobilityModel see the wrapped movement.
///
/// NORMAL: position and velocity are the inner model's.
/// GOING_HOME: straight line from where the node was to its home at a fixed
///     speed; the inner model keeps running but is ignored.
/// AT_HOME: stationary at home (velocity 0) until Resume().
/// Resume() restarts the inner model from the home position with
/// SetPosition (RandomWalk2d, GaussMarkov and SteadyStateRandomWaypoint all
/// restart their walk from the position they are given), so the node does not
/// jump back to where the inner model had wandered off to.
///
/// Home is the inner model's position when it is initialized (t = 0), i.e.
/// the node's initial position, unless set with SetHome.
class HomeChargingMobilityModel : public MobilityModel {
 public:
  enum class State { NORMAL, GOING_HOME, AT_HOME };

  static TypeId GetTypeId();
  HomeChargingMobilityModel();

  /// \brief A snapshot (used by wraparound spectrum channels): copies the
  ///     state and the inner model.
  Ptr<MobilityModel> Copy() const override;

  /// \brief Sets the wrapped model. Must be called before the node is initialized.
  void SetInner(Ptr<MobilityModel> inner);
  Ptr<MobilityModel> GetInner() const;

  void SetHome(const Vector& home);
  Vector GetHome() const;

  State GetState() const;

  /// \brief Walks home in a straight line at speed (m/s) and calls arrived
  ///     once there (right away if the node is already home).
  void GoHome(double speed, Callback<void> arrived);

  /// \brief Hands the node back to the inner model, starting from home.
  void Resume();

 private:
  void DoInitialize() override;
  void DoDispose() override;
  Vector DoGetPosition() const override;
  void DoSetPosition(const Vector& position) override;
  Vector DoGetVelocity() const override;
  int64_t DoAssignStreams(int64_t stream) override;

  void InnerCourseChanged(Ptr<const MobilityModel> inner);
  void Arrive();

  Ptr<MobilityModel> m_inner;
  State m_state;
  Vector m_home;
  bool m_homeSet;
  Vector m_start;
  Vector m_velocity;
  Time m_startTime;
  Time m_arrivalTime;
  EventId m_arrivalEvent;
  Callback<void> m_arrived;
};

}  // namespace rhpman

#endif
