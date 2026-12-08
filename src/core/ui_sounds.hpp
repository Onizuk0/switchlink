#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <vector>

namespace switchlink {

enum class UiSfx : int {
    ModeChange = 0, // paid   - Переход в док/портатив
    Connect    = 1, // landed - Подключение
    Move       = 2, // drift  - Наведение
    Confirm    = 3, // hail   - Нажатие/подтверждение
    Error      = 4, // purr   - Ошибка
    Back       = 5, // perk   - Назад/отмена
    Notify     = 6, // glide  - Уведомление
    Warn       = 7, // latch  - Предупреждение
    Boot       = 8, // boot   - Включение приложения
    Count      = 9
};

class UiSounds {
public:
    UiSounds() = default;
    ~UiSounds() { shutdown(); }
    bool init();
    void shutdown();
    void suspend();
    void resume();
    void set_volume(int percent);
    void play(UiSfx sfx);
private:
    SDL_AudioDeviceID dev_ = 0;
    std::vector<int16_t> clips_[static_cast<int>(UiSfx::Count)];
    uint64_t last_move_ms_ = 0;
    int volume_pct_ = 80;
    bool clips_ready_ = false;
};

} // namespace switchlink
