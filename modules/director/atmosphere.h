// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class idLight;
struct renderLight_s;

namespace director
{
const renderLight_s* LightForPresentation( const idLight& light, renderLight_s& dimmed );
}
