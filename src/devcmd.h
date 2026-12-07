#pragma once

// USB-serial dev commands (see
// docs/superpowers/specs/2026-12-07-dev-api-v2-design.md): the same
// operations as the HTTP debug routes, with no network needed. Lines
// starting with '!' are commands; replies are framed
//   @@BEGIN <cmd>\n <payload> \n@@END <cmd> ok|err [k=v ...]
// so a host can pick them out of interleaved log output. tools/devctl.py
// is the host side.
//
// Non-blocking: reads whatever has arrived and runs complete lines. Call
// from every idle loop (dev-mode loop(), runPortal()'s loop).
void serviceDevCommands();
