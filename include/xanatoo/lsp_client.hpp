// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// A language server process (docs/SOURCE_CODE.md "Layer 3"): stdin / stdout
// pipes with a writer and a reader thread, so the frame loop never blocks
// on the server. Only Linux / macOS desktop builds run servers; elsewhere
// `supported()` is false and `spawn_server` fails.

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace xanatoo::lsp {

struct Process;  // opaque: the child, its pipes and threads

bool supported();
// This process's id, for `initialize` (0 when unknown).
int64_t client_pid();

// `argv[0]` as given when it holds a '/', else searched on PATH; "" when
// not found.
std::string find_program(const std::string& name);

// Starts `argv` in directory `cwd`; its stderr goes to `log_path` (or
// nowhere when empty). Null with `*err` set when it cannot start.
std::shared_ptr<Process> spawn_server(const std::vector<std::string>& argv,
                                      const std::string& cwd,
                                      const std::string& log_path,
                                      std::string* err);

// Queues one message body (framed here) for the server.
void send(Process& p, std::string body);
// Every complete message body read since the last call.
std::vector<std::string> receive(Process& p);
// False once the server exited or its output broke; `why` says how.
bool running(const Process& p, std::string* why = nullptr);

}  // namespace xanatoo::lsp
