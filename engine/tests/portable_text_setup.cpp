/* SPDX-License-Identifier: MPL-2.0 */
// Standalone Windows UI contracts need the same non-Pango backend as desktop main.
// Install before main so scoped mock registrations can restore a valid backend.
#include "app/ui/OriginalTextBackend.h"
namespace {
struct PortableTextSetup {
    PortableTextSetup() { simapp::original::InstallTextBackendIfNeeded(); }
} portableTextSetup;
}