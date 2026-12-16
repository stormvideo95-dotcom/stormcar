#pragma once
// A single buzzer note: frequency in Hz (0 = rest), duration in ms.
// Kept in a header so Arduino's auto-generated prototypes know the type.
struct Note { int f; int d; };
