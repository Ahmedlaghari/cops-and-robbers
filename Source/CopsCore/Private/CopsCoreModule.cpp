// The only file in CopsCore that touches Unreal: it registers the module.
// The standalone test build leaves this file out.
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, CopsCore)
