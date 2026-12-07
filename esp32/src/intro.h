// Power-on intro: a shooter aims at a target, fires, the hit lands, then the title. About 5 s; tap to skip.
#pragma once

namespace Intro {
void play();     // draws over everything on the top layer
bool active();
void skip();
}  // namespace Intro
