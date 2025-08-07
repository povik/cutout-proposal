%{
#include "sta/Network.hh"
#include "sta/Sta.hh"
using sta::PinSet;
using sta::NetSet;
using sta::Net;
using sta::Pin;
using sta::Sta;
using sta::ExceptionMsg;

#include "Cutout.hh"
%}

%include "tcl/StaTclTypes.i"
%include "tcl/Exception.i"

%inline %{

void create_cutout(PinSet *pins, NetSet *nets)
{
	if (cut::cmd_cutout) {
		Sta::sta()->report()->error(2008, "cutout exists");
	}

	PinSet empty_pins;
	NetSet empty_nets;
	if (pins == nullptr)
		pins = &empty_pins;
	if (nets == nullptr)
		nets = &empty_nets;

	cut::cmd_cutout = new cut::Cutout(Sta::sta(), *pins, *nets);
}

void destroy_cutout()
{
	if (cut::cmd_cutout == nullptr) {
		Sta::sta()->report()->error(2009, "no current cutout");
		return;
	}

	Sta::setSta(cut::cmd_cutout->global_sta_);

	delete cut::cmd_cutout;
	cut::cmd_cutout = nullptr;
}

void enter_cutout()
{
	if (cut::cmd_cutout == nullptr) {
		Sta::sta()->report()->error(2010, "no current cutout");
		return;
	}
	Sta::setSta(cut::cmd_cutout->local_sta_);
}

void leave_cutout()
{
	if (cut::cmd_cutout == nullptr) {
		Sta::sta()->report()->error(2011, "no current cutout");
		return;
	}
	Sta::setSta(cut::cmd_cutout->global_sta_);
}

/*
Create a dummy to fix the following:
/Users/pk/repos/cutout-proposal/build/src/CMakeFiles/cut_swig.dir/cutTCL_wrap.cxx:2131:52: error: use of undeclared identifier 'SWIGTYPE_p_Pin'
 2131 |     arg1 = tclListNetworkSet<PinSet, Pin>(objv[1], SWIGTYPE_p_Pin, interp, network);
      |                                                    ^
/Users/pk/repos/cutout-proposal/build/src/CMakeFiles/cut_swig.dir/cutTCL_wrap.cxx:2135:52: error: use of undeclared identifier 'SWIGTYPE_p_Net'
 2135 |     arg2 = tclListNetworkSet<NetSet, Net>(objv[2], SWIGTYPE_p_Net, interp, network);
 */
void _dummy(Pin *, Net *)
{
}

%}
