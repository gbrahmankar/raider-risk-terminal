#pragma once

#include "../clay.h"
#include <stdint.h>

typedef struct {
    intptr_t offset;
    intptr_t memory;
} ClayVideoDemo_Arena;

typedef struct {
    int32_t selectedDocumentIndex;
    float yOffset;
    ClayVideoDemo_Arena frameArena;
} ClayVideoDemo_Data;

ClayVideoDemo_Data ClayVideoDemo_Initialize();
Clay_RenderCommandArray ClayVideoDemo_CreateLayout(ClayVideoDemo_Data *data);
