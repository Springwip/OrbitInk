#pragma once

#include <FreeInkApp.h>

// FreeInkUI's code is a template of its capacities (interactions, handlers): every other pair
// compiles the same screen code again, about 6 KB of flash each. All screens share these two.
// scripts/test_ui_handler_capacity.py checks that they hold what each screen registers.
using ScreenUiApp = freeink::ui::FreeInkApp<32, 7>;  // a page: a list, its header and its bar
using DenseUiApp = freeink::ui::FreeInkApp<56, 12>;  // the reading drawer, and the keyboards' 56 keys
