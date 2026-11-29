#pragma once

// Rule core: pure C++ judgement and calculation (board state, placement
// legality, Action Die wrap-around, scoring formulas).
// Code under Rules/ must not depend on actors, UObjects or networking,
// so it can be unit-tested. Numeric player state and action execution live
// in the GAS layer, which calls into these rules.
// See docs/adr/0001, docs/adr/0002 and docs/adr/0004.

namespace DoE::Rules
{
}
