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
