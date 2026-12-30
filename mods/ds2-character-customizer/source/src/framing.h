#pragma once
#include "editor.h"
namespace wardrobe {
struct Shot { unsigned zoom{};bool back{};bool operator==(const Shot&) const = default; };
// Only camera presets used by the game's stock outfit page. At the two
// close distances feet and leg pouches are outside the frame.
constexpr Shot shotFor(Figure f,const Entry& row,Bits look) {
    const auto m=row.mask;
    if (f==Figure::sam || row.field==Field::character || row.field==Field::experimental) return {};
    // The folded porter hood rests behind the neck. Use the same rear
    // framing as for the scanner, without affecting manual rotation.
    if (f==Figure::porter && row.field==Field::head && (look&foldedHood)) return {2,true};
    if (row.field==Field::portrait || row.field==Field::head) return {3};
    if (row.field==Field::frame || m==pack || m==spare) return {0,true};
    if (m==scanner) return {2,true};
    if (m==cap || m==face) return {3};
    if (m==harmonica || m==balloon) return {2};
    if (m==pod || m==holder) return {1};
    if (f==Figure::fragile) {
        if (m==story::wetHair) return {3};
        if (m==story::hideCollar) return {2};
        if (m==story::relaxed) return {1};
        return {};
    }
    if (f==Figure::bandit) {
        if (m==armor::rearBag) return {0,true};
        if (m==armor::helmet || m==armor::respirator || m==armor::hoodSet) return {3};
        if (m==armor::collar || m==armor::pauldrons) return {2};
        if (m==armor::chestPlate || m==armor::harness || m==armor::armBelts) return {1};
    }
    if (f==Figure::porter) {
        if (m==shoulder || m==clips) return {2};
        if (row.field==Field::bag || (m&(vestRig|vestBags))) return {1};
    }
    return {};
}
}
