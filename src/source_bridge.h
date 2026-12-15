#pragma once
namespace bridge {
    bool Acquire();
    bool IsReady();
    bool Connected();
    void Send(const char* cmd);              // ClientCmd_Unrestricted, SEH-guarded
    void SendFmt(const char* fmt, ...);
    long long NowMs();
    void* EnginePtr();
}
