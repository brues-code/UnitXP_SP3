#pragma once

#include <winsock2.h>

// Attempt to disable TCP delayed acknowledgment
// - https://en.wikipedia.org/wiki/TCP_delayed_acknowledgment
// Vanilla is linked with Winsock 1. But WSAIoctl() is in Winsock 2.

// Attempt to set underlying interface MTU to a smaller value
// so that the connection could pass a stricter path

bool gameSocket_isQuickACK();
bool gameSocket_hasSmallerMTU();
bool gameSocket_hasBiggerWindow();
