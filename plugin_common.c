#include "plugin_common.h"
#include <Common.h>

// Thanks to OSM
// https://github.com/OSM-Made/PS4-Notify/blob/c6d259bc5bd4aa519f5b0ce4f5e27ef7cb01ffdd/Notify.cpp

/* SDK v0.5.1 compat: OrbisNotificationRequest may not be declared in the
   toolchain headers at this version. Define the struct ourselves — the
   kernel ABI is fixed regardless of what the SDK header calls it. */
/* OrbisNotificationRequest is defined in orbis/_types/kernel.h in newer SDK versions.
   Only define it if the kernel header guard hasn't been included yet. */
/* kernel.h uses #pragma once, not an ifdef guard. Use a different sentinel. */
#ifndef _PLUGIN_COMMON_NOTIFICATION_DEFINED_
#define _PLUGIN_COMMON_NOTIFICATION_DEFINED_
#if 0  /* always skip — newer SDK already has OrbisNotificationRequest in kernel.h */
typedef enum { NotificationRequest = 0 } OrbisNotificationRequestType;
typedef struct {
    OrbisNotificationRequestType type;
    int unk1;
    int unk2;
    int unk3;
    int useIconImageUri;
    int targetId;
    char message[1024];
    char unk4[1024];
    char iconUri[1024];
    char unk5[1024];
} OrbisNotificationRequest;
#endif /* if 0 */
#endif /* _PLUGIN_COMMON_NOTIFICATION_DEFINED_ */

// For pre formatted strings
void NotifyStatic(const char* IconUri, const char* text) {
    OrbisNotificationRequest Buffer;
    final_printf("Notify text:\n%s\n", text);
    Buffer.type = NotificationRequest;
    Buffer.unk3 = 0;
    Buffer.useIconImageUri = 1;
    Buffer.targetId = -1;
    strcpy(Buffer.message, text);
    strcpy(Buffer.iconUri, IconUri);
    sceKernelSendNotificationRequest(0, &Buffer, sizeof(Buffer), 0);
}

// For formatted strings
void Notify(const char* IconUri, const char *FMT, ...) {
    OrbisNotificationRequest Buffer;
    memset(&Buffer, 0, sizeof Buffer);          // never feed the kernel leftover stack bytes
    va_list args;
    va_start(args, FMT);
    vsnprintf(Buffer.message, sizeof Buffer.message, FMT, args);
    va_end(args);
    final_printf("Notify message:\n%s\n", Buffer.message);
    Buffer.type = NotificationRequest;
    Buffer.unk3 = 0;
    Buffer.useIconImageUri = 1;
    Buffer.targetId = -1;
    strncpy(Buffer.iconUri, IconUri, sizeof Buffer.iconUri - 1);
    sceKernelSendNotificationRequest(0, &Buffer, sizeof(Buffer), 0);
}
