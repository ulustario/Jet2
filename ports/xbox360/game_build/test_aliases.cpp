// I getter devono seguire i puntatori nativi, non i byte dell'offset x86.
#include "JSRF/Player/CPlayer.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Mission/CTalkRegistry.hpp"
#include <cstdio>
int main() {
    GraffitiSoulList list{};
    GraffitiSoulNode head{};
    if (list.GetHead()!=nullptr) return 1;
    list.head=&head;
    if (list.GetHead()!=&head) return 2;
    CTalkRegistry registry;
    TalkCharacterNode character{};
    if (registry.GetCharacters()!=nullptr) return 3;
    registry.characters=&character;
    if (registry.GetCharacters()!=&character) return 4;
    std::puts("JET2_NATIVE_GAME_ALIASES PASS: typed original pointer getters");
    return 0;
}
