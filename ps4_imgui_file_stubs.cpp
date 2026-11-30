// ps4_imgui_file_stubs.cpp
// Stub implementations of ImGui's file I/O layer.
// Used when IMGUI_DISABLE_DEFAULT_FILE_FUNCTIONS is defined.
// PS4 plugins don't have a writable filesystem for INI persistence — that's fine,
// ImGui just won't save/restore window positions between sessions.

#include "imgui/imgui.h"

ImFileHandle ImFileOpen(const char *filename, const char *mode)
{
    (void)filename; (void)mode;
    return (ImFileHandle)nullptr;
}

bool ImFileClose(ImFileHandle f) { (void)f; return false; }

ImU64 ImFileGetSize(ImFileHandle f) { (void)f; return (ImU64)-1; }

ImU64 ImFileRead(void *data, ImU64 sz, ImU64 count, ImFileHandle f)
{
    (void)data; (void)sz; (void)count; (void)f; return 0;
}

ImU64 ImFileWrite(const void *data, ImU64 sz, ImU64 count, ImFileHandle f)
{
    (void)data; (void)sz; (void)count; (void)f; return 0;
}
