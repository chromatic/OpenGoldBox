#ifndef OPENGOLD_SPEAKER_AUDIO_H
#define OPENGOLD_SPEAKER_AUDIO_H
#include "opengold/por_sound.h"
#include <memory>

namespace opengold::por
{
inline constexpr unsigned speaker_sample_rate = 48000;

// Unchanging samples that copies share. Views remain valid while any copy lives.
class PcmBuffer
{
  public:
    explicit PcmBuffer(std::vector<std::int16_t> samples);
    // Declaring the copies leaves out the moves, so no buffer is ever empty-handed.
    PcmBuffer(const PcmBuffer &) = default;
    PcmBuffer &operator=(const PcmBuffer &) = default;

    [[nodiscard]] std::span<const std::int16_t> samples() const noexcept
    {
        return *samples_;
    }

    [[nodiscard]] static constexpr unsigned sample_rate() noexcept
    {
        return speaker_sample_rate;
    }

    [[nodiscard]] static constexpr unsigned channels() noexcept
    {
        return 1;
    }

    [[nodiscard]] double duration() const noexcept;
    [[nodiscard]] std::vector<std::uint8_t> little_endian_bytes() const;

  private:
    std::shared_ptr<const std::vector<std::int16_t>> samples_;
};

// Mono signed PCM; playback gain/mute belong to the presentation layer.
[[nodiscard]] std::vector<std::int16_t> render_speaker_audio(const SoundEffect &effect);
} // namespace opengold::por
#endif
