#include "game_adapter.h"
#include "source_bridge.h"
namespace game {
void EnsureCheats(bool on) { bridge::Send(on ? "sv_cheats 1" : "sv_cheats 0"); }
} // namespace game
