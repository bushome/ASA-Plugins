#include <API/Base.h>
#include <API/ARK/Ark.h>
#include <Timer.h>
#include "json.hpp"
#include <fstream>
#include <limits>

#pragma comment(lib, "AsaApi.lib")

namespace
{
    constexpr auto timer_id = "BabyStasisFix.UnstasisBabies";
    constexpr auto begin_play = "AShooterGameMode.BeginPlay()";
    int interval_seconds = 0;
    bool hook_installed = false;
    bool timer_registered = false;
}

void UnstasisBabies()
{
    auto& api = AsaApi::GetApiUtils();
    auto* world = api.GetWorld();
    if (!world || api.GetStatus() != AsaApi::ServerStatus::Ready)
        return;

    int counter = 0;
    TArray<AActor*> actors;
    UGameplayStatics::GetAllActorsOfClass(world, APrimalDinoCharacter::GetPrivateStaticClass(), &actors);
    for (AActor* actor : actors)
    {
        if (actor == nullptr)
            continue;

        const int team_id = actor->TargetingTeamField();
        if (team_id < 50000)
            continue;

        APrimalDinoCharacter* dino = static_cast<APrimalDinoCharacter*>(actor);
        if (dino->IsDeadOrDying() || !dino->IsBaby() || !dino->bStasised()())
            continue;

        counter++;
        dino->Unstasis();
    }
    Log::GetLog()->info("Update tick for {} babies. Next tick in {} seconds.", counter, interval_seconds);
}

int ReadInterval()
{
    const std::string config_path = AsaApi::Tools::GetCurrentDir() + "/ArkApi/Plugins/BabyStasisFix/config.json";
    std::ifstream file{ config_path };
    if (!file.is_open())
        throw std::runtime_error("Can't open config.json");

    const auto config = nlohmann::json::parse(file);
    const auto& tick = config.at("tick");
    if (!tick.is_number_integer() || tick < 1 || tick > (std::numeric_limits<int>::max)())
        throw std::runtime_error("BabyStasisFix tick must be a positive integer in seconds");
    return tick.get<int>();
}

// Called when the server is ready, do post-"server ready" initialization here
void OnServerReady()
{
    if (timer_registered)
        return;
    API::Timer::Get().RecurringExecute(timer_id, &UnstasisBabies, interval_seconds, -1, false);
    timer_registered = true;
}

// Hook that triggers once when the server is ready
DECLARE_HOOK(AShooterGameMode_BeginPlay, void, AShooterGameMode*);
void Hook_AShooterGameMode_BeginPlay(AShooterGameMode* _this)
{
    AShooterGameMode_BeginPlay_original(_this);

    try
    {
        OnServerReady();
    }
    catch (const std::exception& error)
    {
        Log::GetLog()->error("Could not start BabyStasisFix timer: {}", error.what());
    }
}

// Called by AsaApi when the plugin is loaded, do pre-"server ready" initialization here
void LoadPlugin()
{
    if (hook_installed)
        return;
    Log::Get().Init("BabyStasisFix");
    interval_seconds = ReadInterval();
    hook_installed = AsaApi::GetHooks().SetHook(begin_play, Hook_AShooterGameMode_BeginPlay,
        &AShooterGameMode_BeginPlay_original);
    if (!hook_installed)
        throw std::runtime_error("Could not install the BabyStasisFix BeginPlay hook");

    try
    {
        if (AsaApi::GetApiUtils().GetStatus() == AsaApi::ServerStatus::Ready)
            OnServerReady();
    }
    catch (...)
    {
        AsaApi::GetHooks().DisableHook(begin_play, Hook_AShooterGameMode_BeginPlay);
        hook_installed = false;
        throw;
    }
}

extern "C" __declspec(dllexport) void Plugin_Init()
{
    LoadPlugin();
}

// Called by AsaApi when the plugin is unloaded, do cleanup here
extern "C" __declspec(dllexport) void Plugin_Unload()
{
    if (hook_installed)
        AsaApi::GetHooks().DisableHook(begin_play, Hook_AShooterGameMode_BeginPlay);
    if (timer_registered)
        API::Timer::Get().UnloadTimer(timer_id);
    hook_installed = false;
    timer_registered = false;
}