#pragma once

#include <sta/ConcreteNetwork.hh>
#include <sta/Network.hh>
#include <sta/NetworkClass.hh>
#include <sta/Report.hh>
#include <sta/Sta.hh>

namespace sta {
class ExceptionPath;
class ExceptionFrom;
class ExceptionTo;
class ExceptionState;
}  // namespace sta

namespace cut {
using sta::Cell;
using sta::Clock;
using sta::ClockSet;
using sta::ConcreteNetwork;
using sta::ExceptionFrom;
using sta::ExceptionPath;
using sta::ExceptionState;
using sta::ExceptionTo;
using sta::Graph;
using sta::Instance;
using sta::InstanceSet;
using sta::Net;
using sta::NetSet;
using sta::Network;
using sta::Pin;
using sta::PinSet;
using sta::Report;
using sta::Sta;
using sta::Tag;
using sta::Vertex;

class IngressArrivalVisitor;

class Cutout
{
 public:
  Cutout(Sta* parent, PinSet& pins, NetSet& nets);
  ~Cutout();

  Sta* global_sta_;
  Sta* local_sta_;

  // global side network
  Graph* graph1_;
  Network* nk1_;
  // local side network
  ConcreteNetwork* nk2_;
  Graph* graph2_;

  Report* report_;

  PinSet included_pins_;
  NetSet included_nets_;
  std::set<Clock*> included_clocks_;
  std::set<ExceptionPath*> included_exception_paths_;

  PinSet ingress_path_pins_;
  PinSet egress_path_pins_;
  PinSet annotate_loads_;

  std::map<const Pin*, Pin*> to_cutout_pin_;
  std::map<const Pin*, Pin*> from_cutout_pin_;
  std::map<Net*, Net*> to_cutout_net_;
  std::map<Net*, Net*> from_cutout_net_;
  std::map<Instance*, Instance*> to_cutout_inst_;
  std::map<Clock*, Clock*> to_cutout_clock_;
  std::map<ExceptionState*, ExceptionState*> to_cutout_exc_state_;

  Instance* top2_;
  Cell* top_cell2_;

  int dummy_wire_counter = 0;

  void importTopPin(const Pin* pin1);
  void importClock(Clock* clock1);
  void importInstance(Instance* inst1);
  void importNet(Net* net1);
  PinSet* importExceptionPinSet(PinSet* set1);
  ClockSet* importExceptionClockSet(ClockSet* set1);
  InstanceSet* importExceptionInstanceSet(InstanceSet* set1);
  ExceptionFrom* importExceptionFrom(ExceptionFrom* from1);
  ExceptionTo* importExceptionTo(ExceptionTo* to1);
  void importExceptionPath(ExceptionPath* exc_path1);
  void importSlewAnnotation(Pin* pin1);
  void importLoadAnnotation(Pin* pin1);

  void importIngressArrivals();
  void importEgressRequireds();

  bool detectIngressPaths(Pin* pin1);
  bool detectEgressPaths(Pin* pin1);
  void inspectTag(Pin* pin1, Tag* tag1);

  friend class IngressArrivalVisitor;
};

extern Cutout* cmd_cutout;

};  // namespace cut
