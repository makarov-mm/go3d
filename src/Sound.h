#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// Short sounds made up at start: the click of a stone set on the board, the clatter of stones taken dropping
// into a lid, a softer knock for a stone put back in its bowl, a bell for a pass, a chord at the end.
class SoundBank {
public:
    enum class Effect { Place, Capture, Return, Pass, GameOver, Click, Count };

    SoundBank();
    void Play(Effect effect) const;

    bool enabled = true;

private:
    std::array<std::vector<std::uint8_t>, static_cast<std::size_t>(Effect::Count)> m_waves;
};
