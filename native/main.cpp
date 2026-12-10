#include "app.hpp"
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(co))return 1;
    int result=0;
    bool trial=false,hidden=false,muted=false;uint32_t seed=0;int argc=0;
    LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argv){for(int i=1;i<argc;i++){std::wstring a=argv[i];if(a==L"--thu-qua")trial=true;else if(a==L"--start-hidden")hidden=true;else if(a==L"--mute")muted=true;else if(a==L"--seed"&&i+1<argc)seed=uint32_t(wcstoul(argv[++i],nullptr,10));}LocalFree(argv);}
    HANDLE singleton=CreateMutexW(nullptr,TRUE,L"Local\\JustSliceNativeSingle");
    if(!singleton||GetLastError()==ERROR_ALREADY_EXISTS){
        if(singleton){if(!hidden){HWND h=FindWindowW(L"JustSliceNative",nullptr);if(h)PostMessageW(h,kh::ActivateMessage,0,0);}CloseHandle(singleton);}
        CoUninitialize();return 0;
    }
    try{
        kh::App app(trial,hidden,muted,false,seed);
        app.run();
    }catch(const std::exception& e){
        std::wstring msg=L"Just Slice: ";for(char c:std::string(e.what()))msg+=wchar_t(static_cast<unsigned char>(c));
        MessageBoxW(nullptr,msg.c_str(),L"Just Slice",MB_OK|MB_ICONERROR);result=1;
    }
    ReleaseMutex(singleton);CloseHandle(singleton);CoUninitialize();return result;
}
