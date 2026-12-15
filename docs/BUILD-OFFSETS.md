# Arctic-L4D build offsets

Mirror of the Arctic-Icarus offset-audit workflow. Most features need NO
offsets: they ride `IVEngineClient::ClientCmd_Unrestricted` (official path,
update-proof). Single tuning point is `src/engine_abi.hpp`:

- `IDX_CLIENTCMD_UNRESTRICTED` - community-reported vtable slot for
  `VEngineClient013` is 105. Re-verify after engine updates by dumping the
  interface vtable and counting to `ClientCmd_Unrestricted`.
- `IDX_IS_CONNECTED` - guarded with SEH; a bad value only silences the trainer.

Netvar-backed memory features are intentionally absent until audited - add
them behind `state::flags.memFeatures` (currently reserved=false).

## Internal layer (UNVERIFIED - confirm before shipping)

All in `src/game_mem.hpp`:

- `IDX_CREATEMOVE` (21) - `IClientMode::CreateMove`. Wrong value crashes on the
  first tick, not at attach. Dump the ClientMode vtable and count.
- `SIG_CLIENTMODE` - `client.dll`, resolves `g_pClientMode` from its
  `mov ecx,[imm32]` load site.
- `SIG_VIEWMATRIX` - `engine.dll`, `movaps xmm0,[g_worldToProject]`.
- `IDX_GET_LOCAL_PLAYER` (12) / `IDX_SET_VIEW_ANGLES` (14) / `IDX_GET_SCREEN_SIZE` (6)
  - `VEngineClient013`.
- `VClient017` - interface name for the netvar walk. If it changes, netvars
  resolve to 0 and every feature silently no-ops instead of crashing.

Netvars are offset-free (RecvTable walk via `IBaseClientDLL::GetAllClasses`).
