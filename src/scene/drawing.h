#pragma once
#ifdef _WIN32
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
namespace drawing = Gdiplus;
#elif defined(__APPLE__)
#include "platform/macos/graphics.h"
namespace drawing = macdraw;
#else
#include "platform/ubuntu/graphics.h"
namespace drawing = cairodraw;
#endif
#include "ui_font.h"
