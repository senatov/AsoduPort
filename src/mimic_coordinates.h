#pragma once

namespace asodu {

// G11 element positions use the original 640x480 BGI screen coordinate
// space (Y down); SLD/JSON vectors use logical dimensions (Y up). The mapper
// converts both axes, including slideY = slideHeight - scaledBgiY.
constexpr int kLegacyScreenWidth = 640;
constexpr int kLegacyScreenHeight = 480;

} // namespace asodu
