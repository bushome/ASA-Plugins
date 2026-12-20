#include <API/Base.h>
#include <API/ARK/Ark.h>
#include <Timer.h>
#include "json.hpp"
#include <chrono>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

#pragma comment(lib, "AsaApi.lib")

namespace
{
    constexpr auto timer_id = "BabyStasisFix.UnstasisBabies";
    constexpr auto begin_play = "AShooterGameMode.BeginPlay()";
}

void UnstasisBabies(int interval_seconds)
{
    auto& api = AsaApi::GetApiUtils();
    auto* world = api.GetWorld();
    if (!world || api.GetStatus() != AsaApi::ServerStatus::Ready)
        return;

    const auto started = std::chrono::steady_clock::now();
    int counter = 0;
    TArray<AActor*> actors;
    UGameplayStatics::GetAllActorsOfClass(world, APrimalDinoCharacter::GetPrivateStaticClass(), &actors);
    const auto enumerated = std::chrono::steady_clock::now();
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
    const auto finished = std::chrono::steady_clock::now();
    using Milliseconds = std::chrono::duration<double, std::milli>;
    Log::GetLog()->info("Update tick for {} babies. Scanned {} dino actors in {:.2f} ms (enumeration {:.2f} ms). Next tick in {} seconds.",
        counter, actors.Num(), Milliseconds(finished - started).count(),
        Milliseconds(enumerated - started).count(), interval_seconds);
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

// Hook that triggers once when the server is ready
DECLARE_HOOK(AShooterGameMode_BeginPlay, void, AShooterGameMode*);
void Hook_AShooterGameMode_BeginPlay(AShooterGameMode* _this);

namespace
{
    // Own the hook and timer together. Partial startup is rolled back, and
    // the game-thread timer never retains a pointer to this object.
    class Runtime
    {
    public:
        explicit Runtime(int interval_seconds) : interval_seconds_(interval_seconds) {}
        Runtime(const Runtime&) = delete;
        Runtime& operator=(const Runtime&) = delete;

        ~Runtime() noexcept
        {
            if (timer_registered_)
            {
                try { API::Timer::Get().UnloadTimer(timer_id); }
                catch (...) { ReportCleanupFailure("timer"); }
            }
            if (hook_installed_)
            {
                try
                {
                    if (!AsaApi::GetHooks().DisableHook(begin_play, Hook_AShooterGameMode_BeginPlay))
                        ReportCleanupFailure("BeginPlay hook");
                }
                catch (...) { ReportCleanupFailure("BeginPlay hook"); }
            }
        }

        void Start()
        {
            hook_installed_ = AsaApi::GetHooks().SetHook(begin_play, Hook_AShooterGameMode_BeginPlay,
                &AShooterGameMode_BeginPlay_original);
            if (!hook_installed_)
                throw std::runtime_error("Could not install the BabyStasisFix BeginPlay hook");

            if (AsaApi::GetApiUtils().GetStatus() == AsaApi::ServerStatus::Ready)
                StartTimer();
        }

        void StartTimer()
        {
            if (timer_registered_)
                return;
            API::Timer::Get().RecurringExecute(timer_id, &UnstasisBabies, interval_seconds_, -1, false,
                interval_seconds_);
            timer_registered_ = true;
        }

    private:
        static void ReportCleanupFailure(const char* resource) noexcept
        {
            try { Log::GetLog()->error("Could not remove BabyStasisFix {}; API module cleanup is required", resource); }
            catch (...) {}
        }

        const int interval_seconds_;
        bool hook_installed_ = false;
        bool timer_registered_ = false;
    };

    std::unique_ptr<Runtime> runtime;
}

void Hook_AShooterGameMode_BeginPlay(AShooterGameMode* _this)
{
    AShooterGameMode_BeginPlay_original(_this);

    try
    {
        if (runtime)
            runtime->StartTimer();
    }
    catch (const std::exception& error)
    {
        try { Log::GetLog()->error("Could not start BabyStasisFix timer: {}", error.what()); }
        catch (...) {}
    }
    catch (...)
    {
        try { Log::GetLog()->error("Could not start BabyStasisFix timer: unknown exception"); }
        catch (...) {}
    }
}

extern "C" __declspec(dllexport) void Plugin_Init()
{
    if (runtime)
        return;
    Log::Get().Init("BabyStasisFix");
    auto next = std::make_unique<Runtime>(ReadInterval());
    next->Start();
    runtime = std::move(next);
}

// Called by AsaApi when the plugin is unloaded, do cleanup here
extern "C" __declspec(dllexport) void Plugin_Unload()
{
    runtime.reset();
}
