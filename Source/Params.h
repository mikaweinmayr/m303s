#pragma once

// Parameter IDs. Every parameter is registered with the APVTS, so the host
// (FL Studio) sees it as automatable.
namespace ParamID
{
    // Acid
    inline constexpr auto wave        = "wave";
    inline constexpr auto cutoff      = "cutoff";
    inline constexpr auto reso        = "reso";
    inline constexpr auto squelch     = "squelch";
    inline constexpr auto decay       = "decay";

    // Notes
    inline constexpr auto mode        = "mode";
    inline constexpr auto arpMode     = "arpMode";
    inline constexpr auto arpOctaves  = "arpOctaves";
    inline constexpr auto scale       = "scale";
    inline constexpr auto rate        = "rate";

    // Melody
    inline constexpr auto genSeed     = "genSeed";
    inline constexpr auto mutate      = "mutate";

    // FX
    inline constexpr auto drive       = "drive";
    inline constexpr auto echo        = "echo";
    inline constexpr auto space       = "space";
    inline constexpr auto pump        = "pump";
    inline constexpr auto volume      = "volume";

    // Sync
    inline constexpr auto tempo       = "tempo";
    inline constexpr auto midiChannel = "midiChannel";
}
