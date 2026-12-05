#include "pad_favourites.h"
#include <cassert>
#include <cstdio>

int main()
{
    using Result = PadFavourites::MidiResult;
    PadFavourites pads;
    for (int channel = 0; channel < 16; ++channel)
    {
        for (int bank = 1; bank <= 4; ++bank)
        {
            pads.setBank(bank);
            for (int pad = 0; pad < 16; ++pad)
            {
                uint8_t on[] = {uint8_t(0x90 | channel), uint8_t(24 + pad), 100};
                uint8_t off[] = {uint8_t(0x80 | channel), uint8_t(24 + pad), 0};
                assert(pads.midi(on, sizeof(on), true) == Result::Recall);
                assert(pads.pending());
                assert(pads.take() == (bank - 1) * 16 + pad);
                assert(!pads.pending());
                assert(pads.midi(off, sizeof(off), true) == Result::Consume);
                assert(pads.midi(on, sizeof(on), false) == Result::Pass);
                assert(pads.midi(off, sizeof(off), true) == Result::Pass);
            }
        }
    }
    uint8_t c0[] = {0x90, 24, 127};
    uint8_t outside[] = {0x90, 40, 127};
    pads.setBank(0);
    assert(pads.midi(c0, sizeof(c0), true) == Result::Pass);
    pads.setBank(1);
    c0[2] = 0;
    assert(pads.midi(c0, sizeof(c0), true) == Result::Pass);
    assert(pads.midi(outside, sizeof(outside), true) == Result::Pass);
    c0[2] = 100;
    assert(pads.midi(c0, sizeof(c0), true) == Result::Recall);
    c0[2] = 0;
    assert(pads.midi(c0, sizeof(c0), true) == Result::Consume);
    std::puts("Pass: 64 slots on 16 channels, note-off, note-on with zero velocity, playback bypass and OFF.");
}
