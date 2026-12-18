#pragma once
#include "app.hpp"
#include "inspect.hpp"

namespace project {
using App = ruins::App;
using Snapshot = ruins::Snapshot;
using ruins::viewport;
inline constexpr std::array pages{
    rift::TexturePage{"atlas.png", 2048, 512},
    rift::TexturePage{"court.png", 1672, 941},
};
} // namespace project
