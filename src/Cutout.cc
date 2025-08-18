#include "Cutout.hh"

#include <assert.h>

#include <search/ClkInfo.hh>
#include <search/Tag.hh>
#include <search/TagGroup.hh>
#include <sta/Clock.hh>
#include <sta/ConcreteNetwork.hh>
#include <sta/Corner.hh>
#include <sta/DcalcAnalysisPt.hh>
#include <sta/ExceptionPath.hh>
#include <sta/Graph.hh>
#include <sta/GraphDelayCalc.hh>
#include <sta/Liberty.hh>
#include <sta/Network.hh>
#include <sta/NetworkClass.hh>
#include <sta/Path.hh>
#include <sta/PortDirection.hh>
#include <sta/Sdc.hh>
#include <sta/Search.hh>

namespace cut {

using sta::ArrivalVisitor;
using sta::Cell;
using sta::ClkInfo;
using sta::Clock;
using sta::ClockEdge;
using sta::ConcreteNetwork;
using sta::Corner;
using sta::CutoutEgressPath;
using sta::CutoutIngressPath;
using sta::DcalcAnalysisPt;
using sta::DcalcAPIndex;
using sta::Edge;
using sta::ExceptionPathType;
using sta::ExceptionState;
using sta::ExceptionStateSet;
using sta::FloatSeq;
using sta::Graph;
using sta::InstancePinIterator;
using sta::LibertyCell;
using sta::LibertyPort;
using sta::Library;
using sta::MinMax;
using sta::NetPinIterator;
using sta::Network;
using sta::NetworkReader;
using sta::Path;
using sta::PathDelay;
using sta::Port;
using sta::RequiredCmp;
using sta::RequiredVisitor;
using sta::RiseFall;
using sta::Slew;
using sta::TagGroupBldr;
using sta::Vertex;
using sta::VertexInEdgeIterator;
using sta::VertexOutEdgeIterator;
using sta::VertexPathIterator;

Cutout* cmd_cutout = nullptr;

Cutout::Cutout(Sta* parent, PinSet& pins, NetSet& nets)
    : global_sta_(parent),
      included_pins_(global_sta_->network()),
      included_nets_(global_sta_->network()),
      report_(global_sta_->report()),
      annotate_loads_(global_sta_->network()),
      ingress_path_pins_(global_sta_->network()),
      egress_path_pins_(global_sta_->network())
{
  global_sta_->findRequireds();

  // create local STA
  local_sta_ = new sta::Sta;
  local_sta_->makeComponents();
  local_sta_->setTclInterp(global_sta_->tclInterp());

  // copy corners, Liberty, units into local STA
  local_sta_->network()->setDefaultLibertyLibrary(
      global_sta_->network()->defaultLibertyLibrary());
  local_sta_->copyUnits(global_sta_->units());
  local_sta_->corners()->copy(global_sta_->corners());
  local_sta_->sdc()->makeCornersAfter(local_sta_->corners());
  graph1_ = global_sta_->graph();

  // transfer network
  nk1_ = global_sta_->network();
  nk2_ = (sta::ConcreteNetwork*) local_sta_->networkReader();
  Library* lib = nk2_->makeLibrary("cutout", NULL);
  std::string top_name = nk1_->name(nk1_->topInstance());
  top_cell2_ = nk2_->makeCell(lib, top_name.c_str(), false, "");
  top2_ = nk2_->makeInstance(top_cell2_, top_name.c_str(), NULL);
  nk2_->setTopInstance(top2_);

  // also add Liberty libraries to the network so that they are visible
  // to Tcl commands when inside the cutout; this requires a fixup
  // when destroying the cutout so that the Liberty libraries are not
  // destroyed with it, see Cutout::~Cutout
  {
    auto lib_iter = nk1_->libertyLibraryIterator();
    while (lib_iter->hasNext()) {
      auto lib = lib_iter->next();
      nk2_->addLibrary(lib);
    }
  }

  included_nets_ = nets;
  for (auto pin1 : pins) {
    included_pins_.insert(pin1);
  }
  for (auto net1 : included_nets_) {
    // for any included net also include all pins
    std::unique_ptr<NetPinIterator> pin_iter1{nk1_->connectedPinIterator(net1)};
    while (pin_iter1->hasNext()) {
      included_pins_.insert(pin_iter1->next());
    }
  }

  // detect paths crossing into and out of cutout
  for (auto pin1 : included_pins_) {
    if (detectIngressPaths(const_cast<Pin*>(pin1))) {
      ingress_path_pins_.insert(const_cast<Pin*>(pin1));
    }
    if (detectEgressPaths(const_cast<Pin*>(pin1))) {
      egress_path_pins_.insert(const_cast<Pin*>(pin1));
    }
  }

  for (auto pin : ingress_path_pins_) {
    assert(!nk1_->direction(pin)->isBidirect() && "bidirect unimplemented");
    VertexPathIterator path_iter(graph1_->pinLoadVertex(pin), nk1_);
    while (path_iter.hasNext()) {
      Path* path = path_iter.next();
      Tag* tag = path->tag(global_sta_);
      inspectTag((Pin*) pin, tag);
    }
  }
  for (auto pin : egress_path_pins_) {
    assert(!nk1_->direction(pin)->isBidirect() && "bidirect unimplemented");
    VertexPathIterator path_iter(graph1_->pinLoadVertex(pin), nk1_);
    while (path_iter.hasNext()) {
      Path* path = path_iter.next();
      Tag* tag = path->tag(global_sta_);
      inspectTag((Pin*) pin, tag);
    }
  }

  // import clock, pins, instances and nets
  for (auto exc_path1 : included_exception_paths_) {
    // To import exceptions, any pin or clock referenced need to
    // be imported too
    if (exc_path1->from()->hasPins()) {
      for (auto pin1 : *exc_path1->from()->pins()) {
        included_pins_.insert(pin1);
      }
    }
    if (exc_path1->from()->hasClocks()) {
      for (auto clock1 : *exc_path1->from()->clks()) {
        included_clocks_.insert(clock1);
      }
    }
    if (exc_path1->from()->hasInstances()) {
      for (auto inst1 : *exc_path1->from()->instances()) {
        importInstance((Instance*) inst1);
      }
    }
    if (exc_path1->to()->hasPins()) {
      for (auto pin1 : *exc_path1->to()->pins()) {
        included_pins_.insert(pin1);
      }
    }
    if (exc_path1->to()->hasClocks()) {
      for (auto clock1 : *exc_path1->to()->clks()) {
        included_clocks_.insert(clock1);
      }
    }
    if (exc_path1->to()->hasInstances()) {
      for (auto inst1 : *exc_path1->to()->instances()) {
        importInstance((Instance*) inst1);
      }
    }
    if (exc_path1->thrus()) {
      for (auto thru : *exc_path1->thrus()) {
        assert(thru->hasObjects() && "thru set on exceptions unsupported");
      }
    }
  }
  for (auto clock1 : included_clocks_) {
    for (auto pin1 : clock1->pins()) {
      included_pins_.insert(pin1);
    }
    for (auto pin1 : clock1->leafPins()) {
      included_pins_.insert(pin1);
    }
  }
  for (auto pin1 : included_pins_) {
    if (nk1_->isTopLevelPort(pin1)) {
      importTopPin(pin1);
    } else {
      importInstance(nk1_->instance(pin1));
    }
  }
  for (auto net1 : included_nets_) {
    importNet(const_cast<Net*>(net1));
  }
  for (auto clock1 : included_clocks_) {
    importClock(clock1);
  }
  local_sta_->networkChanged();
  local_sta_->ensureGraph();
  for (auto exc_path1 : included_exception_paths_) {
    importExceptionPath(exc_path1);
  }
  graph2_ = local_sta_->graph();
  for (auto pin1 : ingress_path_pins_) {
    importSlewAnnotation((Pin*) pin1);
  }
  for (auto pin1 : annotate_loads_) {
    importLoadAnnotation((Pin*) pin1);
  }
  importIngressArrivals();
  importEgressRequireds();
}

void Cutout::inspectTag(Pin* pin1, Tag* tag1)
{
  ClkInfo* clk_info = tag1->clkInfo();
  std::string refusal_cause;

#define UNIMPLEMENTED(condition) \
  if (condition) {               \
    refusal_cause = #condition;  \
    goto unsupported;            \
  }

  if (clk_info) {
    included_clocks_.insert((Clock*) clk_info->clock());
    UNIMPLEMENTED(clk_info->genClkSrc());
    UNIMPLEMENTED(clk_info->isPulseClk());
    UNIMPLEMENTED(clk_info->uncertainties());
    UNIMPLEMENTED(clk_info->crprClkPath(global_sta_));
    UNIMPLEMENTED(clk_info->hasCrprClkPin());
  }

  UNIMPLEMENTED(tag1->inputDelay());
  UNIMPLEMENTED(tag1->isSegmentStart());

  if (tag1->states()) {
    ExceptionStateSet::Iterator iter(tag1->states());
    while (iter.hasNext()) {
      ExceptionState* state = iter.next();
      ExceptionPath* exc_path = state->exception();
      UNIMPLEMENTED(!exc_path->isPathDelay());
      included_exception_paths_.insert(exc_path);
    }
  }

#undef UNIMPLEMENTED
  return;

unsupported:
  report_->error(2001,
                 "unsupported tag on pin %s for crossing into/out of cutout: "
                 "%s (condition '%s')",
                 nk1_->name(pin1),
                 tag1->to_string(true, true, global_sta_).c_str(),
                 refusal_cause.c_str());
}

bool Cutout::detectIngressPaths(Pin* pin1)
{
  Vertex *vertex1, *vertex2;
  graph1_->pinVertices(pin1, vertex1, vertex2);

  bool is_ingress = false;
  Edge* ingress_path = nullptr;

  for (auto vertex : {vertex1, vertex2}) {
    if (vertex != nullptr) {
      VertexInEdgeIterator edge_iter(vertex, graph1_);
      while (edge_iter.hasNext()) {
        Edge* edge = edge_iter.next();
        if (!edge->role()->isTimingCheck()) {
          Vertex* from = edge->from(graph1_);
          if (!included_pins_.count(from->pin())
              || (edge->isWire() && !included_nets_.count(nk1_->net(pin1)))) {
            is_ingress = true;
            ingress_path = edge;
          }
        }
      }
    }
  }

  // See if the vertex has incoming edges from both outside of the cutout
  // and inside of the cutout. This mixed scenario is unsupported and we
  // need to catch it.
  if (is_ingress) {
    for (auto vertex : {vertex1, vertex2}) {
      if (vertex != nullptr) {
        VertexInEdgeIterator edge_iter(vertex, graph1_);
        while (edge_iter.hasNext()) {
          Edge* edge = edge_iter.next();
          if (!edge->role()->isTimingCheck()) {
            Vertex* from = edge->from(graph1_);
            if (included_pins_.count(from->pin())
                && (!edge->isWire() || included_nets_.count(nk1_->net(pin1)))) {
              // Mixed scenario detected
              report_->error(
                  2002,
                  "pin %s has incoming timing edges both from inside and outside "
                  "of the cutout. Either remove %s or add %s to the cutout.",
                  nk1_->name(pin1),
                  from->name(nk1_),
                  ingress_path->from(graph1_)->name(nk1_));
            }
          }
        }
      }
    }
  }

  return is_ingress;
}

bool Cutout::detectEgressPaths(Pin* pin1)
{
  Vertex *vertex1, *vertex2;
  graph1_->pinVertices(pin1, vertex1, vertex2);

  for (auto vertex : {vertex1, vertex2}) {
    if (vertex != nullptr) {
      VertexOutEdgeIterator edge_iter(vertex, graph1_);
      while (edge_iter.hasNext()) {
        Edge* edge = edge_iter.next();
        Vertex* to = edge->to(graph1_);
        if (!included_pins_.count(to->pin())
            || (edge->isWire() && !included_nets_.count(nk1_->net(pin1)))) {
          if (edge->isWire()) {
            annotate_loads_.insert(pin1);
          }
          return true;
        }
      }
    }
  }
  return false;
}

void Cutout::importClock(Clock* clock1)
{
  std::string refusal_cause;
#define UNIMPLEMENTED(condition) \
  if (condition) {               \
    refusal_cause = #condition;  \
    goto unsupported;            \
  }

  UNIMPLEMENTED(clock1->isVirtual())
  UNIMPLEMENTED(clock1->leafPins() != clock1->pins())
  UNIMPLEMENTED(clock1->uncertainties())
  UNIMPLEMENTED(clock1->isGenerated())
  UNIMPLEMENTED(clock1->invert())
  UNIMPLEMENTED(clock1->edges())
  // TODO: import slew limits

  {
    PinSet* pins2 = new PinSet(nk2_);
    for (auto pin1 : clock1->pins()) {
      pins2->insert(to_cutout_pin_[pin1]);
    }
    FloatSeq* waveform = new FloatSeq();
    *waveform = *clock1->waveform();
    Clock* clock2 = local_sta_->sdc()->makeClock(clock1->name(),
                                                 pins2,
                                                 false,
                                                 clock1->period(),
                                                 waveform,
                                                 (char*) clock1->comment());
    to_cutout_clock_[clock1] = clock2;
  }

#undef UNIMPLEMENTED
  return;

unsupported:
  report_->error(
      2003,
      "unsupported clock for importing into cutout: %s (condition '%s')",
      clock1->name(),
      refusal_cause.c_str());
}

void Cutout::importTopPin(const Pin* pin1)
{
  Port* port1 = nk1_->port(pin1);
  Port* port2 = nk2_->makePort(top_cell2_, nk1_->name(port1));
  nk2_->setDirection(port2, nk1_->direction(port1));
  Pin* pin2 = nk2_->makePin(top2_, port2, NULL);
  to_cutout_pin_[pin1] = pin2;
  from_cutout_pin_[pin2] = (Pin*) pin1;
}

void Cutout::importInstance(Instance* inst1)
{
  if (!to_cutout_inst_.count(inst1)) {
    LibertyCell* cell = nk1_->libertyCell(inst1);
    if (!cell) {
      report_->error(
          2004,
          "cannot import instance %s of a non-liberty cell into cutout",
          nk1_->name(inst1));
    }
    // TODO: check inst1 parent instance
    Instance* inst2
        = nk2_->makeInstance(cell, nk1_->name(inst1), nk2_->topInstance());
    nk2_->makePins(inst2);

    std::unique_ptr<InstancePinIterator> pin_iter1{nk1_->pinIterator(inst1)};
    while (pin_iter1->hasNext()) {
      Pin* pin1 = pin_iter1->next();
      Pin* pin2 = nk2_->findPin(inst2, nk1_->port(pin1));
      if (!pin2) {
        report_->error(2005,
                       "failed to find pin %s on the cutout side when "
                       "importing instance %s of %s",
                       nk1_->name(pin1),
                       nk1_->name(inst1),
                       cell->name());
      }
      to_cutout_pin_[pin1] = pin2;
      from_cutout_pin_[pin2] = pin1;
    }
    to_cutout_inst_[inst1] = inst2;
  }
}

void Cutout::importNet(Net* net1)
{
  Net* net2 = nk2_->makeNet(nk1_->name(net1), nk2_->topInstance());

  std::unique_ptr<NetPinIterator> pin_iter1{nk1_->connectedPinIterator(net1)};
  while (pin_iter1->hasNext()) {
    Pin* pin1 = const_cast<Pin*>(pin_iter1->next());
    if (!to_cutout_pin_.count(pin1)) {
      report_->error(2006,
                     "missing pin %s on the cutout side when importing net %s",
                     nk1_->name(pin1),
                     nk1_->name(net1));
    }

    Pin* pin2 = to_cutout_pin_.at(pin1);
    if (nk1_->isTopLevelPort(pin1)) {
      nk2_->makeTerm(pin2, net2);
    } else {
      nk2_->connect(nk2_->instance(pin2), nk2_->port(pin2), net2);
    }
  }

  to_cutout_net_[net1] = net2;
}

PinSet* Cutout::importExceptionPinSet(PinSet* set1)
{
  if (set1) {
    PinSet* set2 = new PinSet(nk2_);
    for (auto pin1 : *set1) {
      set2->insert(to_cutout_pin_.at(pin1));
    }
    return set2;
  } else {
    return nullptr;
  }
}

ClockSet* Cutout::importExceptionClockSet(ClockSet* set1)
{
  if (set1) {
    ClockSet* set2 = new ClockSet();
    for (auto clock1 : *set1) {
      set2->insert(to_cutout_clock_.at(clock1));
    }
    return set2;
  } else {
    return nullptr;
  }
}

InstanceSet* Cutout::importExceptionInstanceSet(InstanceSet* set1)
{
  if (set1) {
    InstanceSet* set2 = new InstanceSet(nk2_);
    for (auto inst1 : *set1) {
      set2->insert(to_cutout_inst_.at((Instance*) inst1));
    }
    return set2;
  } else {
    return nullptr;
  }
}

ExceptionFrom* Cutout::importExceptionFrom(ExceptionFrom* from1)
{
  return local_sta_->sdc()->makeExceptionFrom(
      importExceptionPinSet(from1->pins()),
      importExceptionClockSet(from1->clks()),
      importExceptionInstanceSet(from1->instances()),
      from1->transition());
}

ExceptionTo* Cutout::importExceptionTo(ExceptionTo* to1)
{
  return local_sta_->sdc()->makeExceptionTo(
      importExceptionPinSet(to1->pins()),
      importExceptionClockSet(to1->clks()),
      importExceptionInstanceSet(to1->instances()),
      to1->transition(),
      to1->endTransition());
}

void Cutout::importExceptionPath(ExceptionPath* exc_path1)
{
  switch (exc_path1->type()) {
    case ExceptionPathType::path_delay: {
      PathDelay* path_delay = (PathDelay*) exc_path1;
      assert(!exc_path1->thrus() && "exception paths with thrus unsupported");
      local_sta_->sdc()->makePathDelay(importExceptionFrom(exc_path1->from()),
                                       nullptr,
                                       importExceptionTo(exc_path1->to()),
                                       path_delay->minMax()->asMinMax(),
                                       path_delay->ignoreClkLatency(),
                                       path_delay->breakPath(),
                                       path_delay->delay(),
                                       path_delay->comment());
      break;
    }
    default:
      report_->error(2007,
                     "cutout involves unsupported exception path: %s",
                     exc_path1->asString(nk1_));
  }

  // HACK: Find the exception with the highest ID to find the exception
  // we have just added. This needs a better method.
  ExceptionPath* exc_path2 = nullptr;
  for (auto candidate : *local_sta_->sdc()->exceptions()) {
    if (!exc_path2 || candidate->id() > exc_path2->id()) {
      exc_path2 = candidate;
    }
  }
  assert(exc_path2);

  ExceptionState* state1 = exc_path1->firstState();
  ExceptionState* state2 = exc_path2->firstState();
  for (; state1 && state2;
       state1 = state1->nextState(), state2 = state2->nextState()) {
    to_cutout_exc_state_[state1] = state2;
  }
}

void Cutout::importSlewAnnotation(Pin* pin1)
{
  assert(!nk1_->direction(pin1)->isBidirect() && "bidirect unimplemented");
  Vertex* vertex1 = graph1_->pinLoadVertex(pin1);
  Vertex* vertex2 = graph2_->pinLoadVertex(to_cutout_pin_.at(pin1));
  for (const DcalcAnalysisPt* dcalc_ap :
       global_sta_->corners()->dcalcAnalysisPts()) {
    DcalcAPIndex ap_index = dcalc_ap->index();
    for (const RiseFall* rf : RiseFall::range()) {
      Slew slew = graph1_->slew(vertex1, rf, ap_index);
      graph2_->setSlew(vertex2, rf, ap_index, slew);
      vertex2->setSlewAnnotated(true, rf, ap_index);
    }
  }
  local_sta_->graphDelayCalc()->delayInvalid(vertex2);
}

void Cutout::importLoadAnnotation(Pin* pin1)
{
  Net* net1 = nk1_->net(pin1);
  if (net1) {
    Pin* pin2 = to_cutout_pin_.at(pin1);
    Net* net2 = local_sta_->makeNet(
        ("load_dummy" + std::to_string(dummy_wire_counter++)).c_str(), top2_);
    local_sta_->connectPin(nk2_->instance(pin2), nk2_->port(pin2), net2);

    for (Corner* corner1 : global_sta_->corners()->corners()) {
      Corner* corner2 = local_sta_->corners()->findCorner(corner1->index());
      for (const MinMax* mm : MinMax::range()) {
        float pin_cap, wire_cap;
        float pin1_cap;
        LibertyPort* port = nk1_->libertyPort(pin1);
        if (port) {
          // FIXME: verify what we should be passing to cornerPort. is mm
          // correct?
          pin1_cap = port->cornerPort(corner1, mm)->capacitance(mm);
        }
        global_sta_->connectedCap(net1, corner1, mm, pin_cap, wire_cap);
        local_sta_->setNetWireCap(net2,
                                  true,
                                  corner2,
                                  mm->asMinMaxAll(),
                                  pin_cap + wire_cap - pin1_cap);
      }
    }
  }
}

class IngressArrivalVisitor : public ArrivalVisitor
{
 public:
  IngressArrivalVisitor(Cutout* cutout)
      : ArrivalVisitor(cutout->global_sta_), cutout_(cutout)
  {
  }
  ~IngressArrivalVisitor() {};

  // collect arrivals induced by edges from vertices outside
  // of the cutout ("ingress arrivals")
  void collectIngressArrivals(Vertex* vertex)
  {
    tag_bldr_->init(vertex);

    // would require init of tag_bldr_crpr_
    assert(!crpr_active_ && "crpr unimplemented");

    if (!sdc_->isPathDelayInternalFromBreak(vertex->pin())) {
      visitIngressPaths(vertex);
    }
  }

  void visitIngressPaths(Vertex* to_vertex)
  {
    VertexInEdgeIterator edge_iter(to_vertex, graph_);
    while (edge_iter.hasNext()) {
      Edge* edge = edge_iter.next();
      Vertex* from = edge->from(graph_);
      Vertex* to = edge->to(graph_);
      if (!cutout_->included_pins_.count(from->pin())
          || (edge->isWire()
              && !cutout_->included_nets_.count(network_->net(to->pin())))) {
        visitEdge(from->pin(), from, edge, to->pin(), to);
      }
    }
  }

  TagGroupBldr* tagBuilder() { return tag_bldr_; }

 protected:
  Cutout* cutout_;
};

void Cutout::importIngressArrivals()
{
  IngressArrivalVisitor visitor(this);
  visitor.init(false);
  for (auto pin1 : ingress_path_pins_) {
    assert(!nk1_->direction(pin1)->isBidirect() && "bidirect unimplemented");
    visitor.collectIngressArrivals(graph1_->pinLoadVertex(pin1));
    auto builder = visitor.tagBuilder();
    for (auto const [tag, path_index] : builder->pathIndexMap()) {
      auto path = new CutoutIngressPath;
      path->path_ap
          = local_sta_->corners()->findPathAnalysisPt(tag->pathAPIndex());
      if (tag->clkEdge()) {
        auto clk_rf = tag->clkEdge()->transition();
        path->clk_edge
            = to_cutout_clock_.at((Clock*) tag->clock())->edge(clk_rf);
        path->clk_src = to_cutout_pin_.at(tag->clkSrc());
        path->clk_is_propagated = tag->clkInfo()->isPropagated();
        path->clk_insertion = tag->clkInfo()->insertion();
        path->clk_latency = tag->clkInfo()->latency();
      }
      path->rf = tag->transition();
      path->is_clk = tag->isClock();
      path->arrival = builder->arrival(path_index);
      if (tag->states()) {
        for (auto state1 : *tag->states()) {
          path->states.insert(to_cutout_exc_state_.at(state1));
        }
      }
      Pin* pin2 = to_cutout_pin_.at(pin1);
      local_sta_->sdc()->addCutoutIngressPath(pin2, path);
    }
  }
}

class EgressRequiredVisitor : public RequiredVisitor
{
 public:
  EgressRequiredVisitor(Cutout* cutout)
      : RequiredVisitor(cutout->global_sta_), cutout_(cutout)
  {
  }
  ~EgressRequiredVisitor() {};

  // collect arrivals induced by edges from vertices outside
  // of the cutout ("ingress arrivals")
  void collectEgressRequireds(Vertex* vertex)
  {
    required_cmp_->requiredsInit(vertex, this);
    visitEgressPaths(vertex);
  }

  void visitEgressPaths(Vertex* from)
  {
    VertexOutEdgeIterator edge_iter(from, graph_);
    while (edge_iter.hasNext()) {
      Edge* edge = edge_iter.next();
      Vertex* to = edge->to(graph_);
      if (!cutout_->included_pins_.count(to->pin())
          || (edge->isWire()
              && !cutout_->included_nets_.count(network_->net(from->pin())))) {
        visitEdge(from->pin(), from, edge, to->pin(), to);
      }
    }
  }

  RequiredCmp* requiredCmp() { return required_cmp_; }

 protected:
  Cutout* cutout_;
};

void Cutout::importEgressRequireds()
{
  EgressRequiredVisitor visitor(this);
  for (auto pin1 : egress_path_pins_) {
    assert(!nk1_->direction(pin1)->isBidirect() && "bidirect unimplemented");
    Vertex* vertex1 = graph1_->pinLoadVertex(pin1);
    visitor.collectEgressRequireds(vertex1);
    auto required_cmp = visitor.requiredCmp();
    VertexPathIterator path_iter(vertex1, global_sta_);
    while (path_iter.hasNext()) {
      Path* sta_path = path_iter.next();
      Tag* tag = sta_path->tag(global_sta_);
      auto path = new CutoutEgressPath;
      path->path_ap
          = local_sta_->corners()->findPathAnalysisPt(tag->pathAPIndex());
      if (tag->clkEdge()) {
        auto clk_rf = tag->clkEdge()->transition();
        path->clk_edge
            = to_cutout_clock_.at((Clock*) tag->clock())->edge(clk_rf);
        path->clk_src = to_cutout_pin_.at(tag->clkSrc());
        path->clk_is_propagated = tag->clkInfo()->isPropagated();
        path->clk_insertion = tag->clkInfo()->insertion();
        path->clk_latency = tag->clkInfo()->latency();
      }
      path->rf = tag->transition();
      path->is_clk = tag->isClock();
      path->required = required_cmp->required(sta_path->pathIndex(global_sta_));
      if (tag->states()) {
        for (auto state1 : *tag->states()) {
          path->states.insert(to_cutout_exc_state_.at(state1));
        }
      }
      Pin* pin2 = to_cutout_pin_.at(pin1);
      local_sta_->sdc()->addCutoutEgressPath(pin2, path);
    }
  }
}

Cutout::~Cutout()
{
  for (auto it = nk2_->library_seq_.begin(); it != nk2_->library_seq_.end();) {
    if (strcmp((*it)->name(), "cutout")) {
      delete *it;
      it = nk2_->library_seq_.erase(it);
    } else {
      it++;
    }
  }

  delete local_sta_;
}

};  // namespace cut
