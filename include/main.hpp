#pragma once

// Include the modloader header, which allows us to tell the modloader which mod
// this is, and the version etc.
#include "scotland2/loader.hpp"

// beatsaber-hook is a modding framework that lets us call functions and fetch
// field values from in the game It also allows creating objects, configuration,
// and importantly, hooking methods to modify their values
#include "modconfig.hpp"
#include "beatsaber-hook/hooking.hpp"
#include "beatsaber-hook/api.hpp"

#include "_config.hpp"
