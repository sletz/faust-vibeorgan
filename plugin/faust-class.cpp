/************************************************************************
 Architecture of the engine (plugin/OrganHost.h) and of the tests: the bare Faust
 class, with the dsp, UI and Meta definitions it derives from inlined (-i),
 so that the plugin compiles without the Faust headers.
 ************************************************************************/

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "faust/gui/UI.h"
#include "faust/gui/meta.h"
#include "faust/dsp/dsp.h"

<<includeIntrinsic>>

<<includeclass>>
