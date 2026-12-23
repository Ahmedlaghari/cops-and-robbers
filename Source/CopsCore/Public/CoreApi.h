#pragma once

// CR_API marks the functions and classes that other modules may use.
// The Unreal editor builds CopsCore as a DLL, so they must be exported.
// The standalone tests and the packaged game link it directly, so it is empty.
// CopsCore.Build.cs sets COPSCORE_SHARED and COPSCORE_BUILDING.
#if defined(COPSCORE_SHARED)
    #if defined(COPSCORE_BUILDING)
        #define CR_API __declspec(dllexport)
    #else
        #define CR_API __declspec(dllimport)
    #endif
#else
    #define CR_API
#endif
