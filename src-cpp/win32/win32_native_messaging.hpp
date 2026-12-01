#pragma once

#include "core/json.hpp"
#include <optional>
#include <string>

namespace sdl::win32 {

// Checks if command-line args indicate Chrome/Edge Native Messaging host mode (--parent-window=...).
bool is_native_messaging_invocation();

// Reads a 4-byte LE length-prefixed JSON message from a Win32 HANDLE (STD_INPUT_HANDLE).
std::optional<JsonValue> read_native_message_handle(void* stdin_handle, std::string* err = nullptr);

// Writes a 4-byte LE length-prefixed JSON message to a Win32 HANDLE (STD_OUTPUT_HANDLE).
bool write_native_message_handle(void* stdout_handle, const JsonValue& payload, std::string* err = nullptr);

// Executes the native messaging host loop/handshake using Win32 stdio handles and CreateProcessW.
int run_native_messaging_host();

} // namespace sdl::win32
