#include <cassert>
#include <cstdint>
#include <cstdio>

#include "fire_gate.hpp"

void run_fire_gate_tests()
{
  using alc::FireGate;
  constexpr int64_t A { FireGate::M_ANNOUNCE_MS };

  // The window is the whole 300 ms report burst (owner, 2026-12-01).
  static_assert(FireGate::M_ANNOUNCE_MS == 300);

  // First true raises one announce and holds the output; it asserts at the window's end.
  {
    FireGate gate {};
    assert(!gate.Update(true, 0));
    assert(gate.TakeAnnounceDue());
    assert(!gate.TakeAnnounceDue());
    assert(!gate.Update(true, A - 1));
    assert(!gate.TakeAnnounceDue());
    assert(gate.Update(true, A));
    assert(gate.Update(true, A + 1));
    assert(!gate.TakeAnnounceDue());
  }

  // No condition: false, nothing announced.
  {
    FireGate gate {};
    assert(!gate.Update(false, 0));
    assert(!gate.TakeAnnounceDue());
  }

  // A falling condition resets: a new announce, permit only a full window after the new start.
  {
    FireGate gate {};
    assert(!gate.Update(true, 0));
    assert(gate.TakeAnnounceDue());
    assert(!gate.Update(false, 50));
    assert(!gate.Update(true, 60));
    assert(gate.TakeAnnounceDue());
    assert(!gate.Update(true, 60 + A - 1));
    assert(gate.Update(true, 60 + A));
  }

  // A condition that fell after permit needs a fresh window.
  {
    FireGate gate {};
    gate.Update(true, 0);
    assert(gate.TakeAnnounceDue());
    assert(gate.Update(true, A));
    assert(!gate.Update(false, A + 1));
    assert(!gate.Update(true, A + 2));
    assert(gate.TakeAnnounceDue());
    assert(!gate.Update(true, A + 2 + A - 1));
    assert(gate.Update(true, A + 2 + A));
  }

  // Skip() after the announce permits at once, and keeps permitting while the condition holds.
  {
    FireGate gate {};
    assert(!gate.Update(true, 0));
    assert(gate.TakeAnnounceDue());
    gate.Skip();
    assert(gate.Update(true, 1));
    assert(gate.Update(true, 2));
  }

  // Skip() before the first Update() of the condition has no effect.
  {
    FireGate gate {};
    gate.Skip();
    assert(!gate.Update(true, 0));
    assert(gate.TakeAnnounceDue());
    assert(!gate.Update(true, 50));
  }

  // Skip() with no condition has no effect, and an earlier Skip() does not survive a fall.
  {
    FireGate gate {};
    gate.Update(true, 0);
    gate.Skip();
    assert(gate.Update(true, 1));
    assert(!gate.Update(false, 2));
    assert(!gate.Update(true, 3));
    assert(gate.TakeAnnounceDue());
    assert(!gate.Update(true, 4));
    assert(gate.Update(true, 3 + A));
  }

  // Skip() on the same tick, after Update() returned false, permits the same-tick re-Update.
  {
    FireGate gate {};
    assert(!gate.Update(true, 10));
    gate.Skip();
    assert(gate.Update(true, 10));
  }

  // Time before the start is "not yet elapsed".
  {
    FireGate gate {};
    assert(!gate.Update(true, 1000));
    assert(!gate.Update(true, 500));
    assert(!gate.Update(true, 1000 + A - 1));
    assert(gate.Update(true, 1000 + A));
  }

  std::printf("fire_gate tests passed\n");
}
