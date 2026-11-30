/// \file home-charging-mobility-model.cc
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

#include "home-charging-mobility-model.h"

#include "ns3/abort.h"
#include "ns3/log.h"
#include "ns3/simulator.h"

namespace rhpman {

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("HomeChargingMobilityModel");
NS_OBJECT_ENSURE_REGISTERED(HomeChargingMobilityModel);

TypeId HomeChargingMobilityModel::GetTypeId() {
  static TypeId tid = TypeId("rhpman::HomeChargingMobilityModel")
                          .SetParent<MobilityModel>()
                          .AddConstructor<HomeChargingMobilityModel>();
  return tid;
}

HomeChargingMobilityModel::HomeChargingMobilityModel() : m_state(State::NORMAL), m_homeSet(false) {}

Ptr<MobilityModel> HomeChargingMobilityModel::Copy() const {
  Ptr<HomeChargingMobilityModel> copy = CreateObject<HomeChargingMobilityModel>(*this);
  copy->m_inner = m_inner->Copy();
  copy->m_arrivalEvent = EventId();
  copy->m_arrived = Callback<void>();
  return copy;
}

void HomeChargingMobilityModel::SetInner(Ptr<MobilityModel> inner) {
  NS_ABORT_MSG_IF(inner == nullptr, "HomeChargingMobilityModel needs an inner model");
  m_inner = inner;
  m_inner->TraceConnectWithoutContext(
      "CourseChange",
      MakeCallback(&HomeChargingMobilityModel::InnerCourseChanged, this));
}

Ptr<MobilityModel> HomeChargingMobilityModel::GetInner() const { return m_inner; }

void HomeChargingMobilityModel::SetHome(const Vector& home) {
  m_home = home;
  m_homeSet = true;
}

Vector HomeChargingMobilityModel::GetHome() const { return m_home; }

HomeChargingMobilityModel::State HomeChargingMobilityModel::GetState() const { return m_state; }

void HomeChargingMobilityModel::DoInitialize() {
  // the inner model is not aggregated to the node, so the node does not initialize it
  m_inner->Initialize();
  // SteadyStateRandomWaypoint only picks its initial position here
  if (!m_homeSet) SetHome(m_inner->GetPosition());
  MobilityModel::DoInitialize();
}

void HomeChargingMobilityModel::DoDispose() {
  m_arrivalEvent.Cancel();
  m_arrived = Callback<void>();
  if (m_inner) m_inner->Dispose();
  m_inner = nullptr;
  MobilityModel::DoDispose();
}

Vector HomeChargingMobilityModel::DoGetPosition() const {
  switch (m_state) {
    case State::GOING_HOME: {
      if (Simulator::Now() >= m_arrivalTime) return m_home;
      double t = (Simulator::Now() - m_startTime).GetSeconds();
      return Vector(
          m_start.x + m_velocity.x * t,
          m_start.y + m_velocity.y * t,
          m_start.z + m_velocity.z * t);
    }
    case State::AT_HOME:
      return m_home;
    case State::NORMAL:
    default:
      return m_inner->GetPosition();
  }
}

void HomeChargingMobilityModel::DoSetPosition(const Vector& position) {
  NS_ABORT_MSG_IF(
      m_state != State::NORMAL,
      "HomeChargingMobilityModel: cannot set the position of a node that is going home or "
      "charging");
  m_inner->SetPosition(position);
}

Vector HomeChargingMobilityModel::DoGetVelocity() const {
  switch (m_state) {
    case State::GOING_HOME:
      return Simulator::Now() < m_arrivalTime ? m_velocity : Vector(0, 0, 0);
    case State::AT_HOME:
      return Vector(0, 0, 0);
    case State::NORMAL:
    default:
      return m_inner->GetVelocity();
  }
}

int64_t HomeChargingMobilityModel::DoAssignStreams(int64_t stream) {
  return m_inner->AssignStreams(stream);
}

void HomeChargingMobilityModel::InnerCourseChanged(Ptr<const MobilityModel>) {
  if (m_state == State::NORMAL) NotifyCourseChange();
}

void HomeChargingMobilityModel::GoHome(double speed, Callback<void> arrived) {
  NS_ABORT_MSG_IF(m_state != State::NORMAL, "HomeChargingMobilityModel: already going home");
  NS_ABORT_MSG_IF(!(speed > 0), "HomeChargingMobilityModel: speed must be > 0");
  m_start = m_inner->GetPosition();
  m_startTime = Simulator::Now();
  m_arrived = arrived;
  m_state = State::GOING_HOME;

  Vector delta = m_home - m_start;
  double distance = delta.GetLength();
  if (distance < 1e-9) {
    m_velocity = Vector(0, 0, 0);
    m_arrivalTime = Simulator::Now();
  } else {
    m_velocity =
        Vector(delta.x / distance * speed, delta.y / distance * speed, delta.z / distance * speed);
    m_arrivalTime = Simulator::Now() + Seconds(distance / speed);
  }
  NotifyCourseChange();
  m_arrivalEvent = Simulator::
      Schedule(m_arrivalTime - Simulator::Now(), &HomeChargingMobilityModel::Arrive, this);
}

void HomeChargingMobilityModel::Arrive() {
  m_state = State::AT_HOME;
  NotifyCourseChange();
  if (!m_arrived.IsNull()) m_arrived();
}

void HomeChargingMobilityModel::Resume() {
  if (m_state == State::NORMAL) return;
  m_arrivalEvent.Cancel();
  m_state = State::NORMAL;
  // the inner models restart their walk from the position they are given
  m_inner->SetPosition(m_home);
  NotifyCourseChange();
}

}  // namespace rhpman
