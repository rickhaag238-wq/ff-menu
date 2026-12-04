#include "Headers/ModMenu.hpp"
#include "Include/zygisk.hpp"
#include <cstring>

using zygisk::Api;
using zygisk::AppSpecializeArgs;

static const char* kTargets[] = { "com.dts.freefireth", "com.dts.freefiremax" };

class MyModule : public zygisk::ModuleBase {
public:
    void onLoad(Api *_api, JNIEnv *_env) override { api = _api; env = _env; }
    void preAppSpecialize(AppSpecializeArgs *args) override {
        auto p = env->GetStringUTFChars(args->nice_name, nullptr);
        for (auto t : kTargets) if (strcmp(p, t) == 0) enableHack = true;
        env->ReleaseStringUTFChars(args->nice_name, p);
        if (!enableHack) api->setOption(zygisk::Option::DLCLOSE_MODULE_LIBRARY);
    }
    void postAppSpecialize(const AppSpecializeArgs *) override {
        if (!enableHack) { api->setOption(zygisk::Option::DLCLOSE_MODULE_LIBRARY); return; }
        std::thread([] { ModMenu::HackThread(); }).detach();
    }
private:
    Api *api{}; JNIEnv *env{}; bool enableHack{};
};
REGISTER_ZYGISK_MODULE(MyModule)
