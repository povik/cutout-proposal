#include <tcl.h>
#include <tclreadline.h>

#include <sta/Sta.hh>
#include <sta/StaMain.hh>

extern "C" {
extern int Sta_Init(Tcl_Interp* interp);
extern int Cut_swig_Init(Tcl_Interp* interp);
}

namespace sta {
extern const char* tcl_inits[];
}

namespace cut {
extern const char* cut_swig_tcl_inits[];
}

static int tcl_main(Tcl_Interp* interp)
{
  int ret;

#define CHECK(f)             \
  if ((ret = (f)) != TCL_OK) \
    return ret;

  CHECK(Tcl_Init(interp))
  CHECK(Tclreadline_Init(interp))
  Tcl_StaticPackage(
      interp, "tclreadline", Tclreadline_Init, Tclreadline_SafeInit);
  CHECK(Tcl_EvalFile(interp, TCLRL_LIBRARY "/tclreadlineInit.tcl"))

  sta::initSta();
  sta::Sta* sta = new sta::Sta;
  sta::Sta::setSta(sta);
  sta->makeComponents();
  sta->setTclInterp(interp);
  Sta_Init(interp);
  Cut_swig_Init(interp);
  sta::evalTclInit(interp, sta::tcl_inits);
  sta::evalTclInit(interp, cut::cut_swig_tcl_inits);

  CHECK(Tcl_Eval(interp, "namespace import sta::*"))
  // `history` can fail. OpenROAD codebase says this is due to
  // some distributions deploying a broken script. In any case
  // purposefully don't check the error code here.
  Tcl_Eval(interp, "history");
  CHECK(Tcl_Eval(interp, "history event"))
  CHECK(Tcl_Eval(interp, "::tclreadline::readline builtincompleter true"))
  CHECK(Tcl_Eval(
      interp,
      "::tclreadline::readline customcompleter ::tclreadline::ScriptCompleter"))

  if (!Tcl_GetStartupScript(NULL)) {
    return Tcl_Eval(interp, "::tclreadline::Loop");
  }

  return TCL_OK;
#undef CHECK
}

int main(int argc, char* argv[])
{
  Tcl_Main(argc, argv, tcl_main);
  return 0;
}
