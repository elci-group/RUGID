"""Bounded TexMat fragment triage, one parent's immutable shard stream.

All inputs are quantized nonnegative assessor outputs, not measured optics.
Gameplay/slab broadphase flags must be supplied before occlusion/PDVCV pruning.
The caller retains parent state; this module never owns physical shard objects.
"""
from dataclasses import dataclass
from heapq import heappush, heapreplace
from typing import Iterable


@dataclass(frozen=True, slots=True)
class Shard:
    ident: int                    # Stable, unique ID within this parent/epoch
    projected_q8: int             # 256 = one apparent pixel (0 if invisible)
    glint_q16: int                # observer-specific Luminar salience, independent of size
    mass_mg: int                  # Safe integer tally, not estimated from apparent size
    mandatory: bool = False       # Can affect gameplay, including occluded contacts


@dataclass(frozen=True, slots=True)
class Budget:
    fine: int = 32
    instanced: int = 128
    glint: int = 16
    fine_q8: int = 768
    instance_q8: int = 256
    aggregate_q8: int = 32
    glint_q16: int = 2048


@dataclass(frozen=True, slots=True)
class Schedule:
    fine: tuple[int, ...]
    instanced: tuple[int, ...]
    glints: tuple[int, ...]
    aggregate: tuple[int, int]    # shard count, mass in mg
    dormant: tuple[int, int]
    mandatory_total: int
    fallback_required: bool      # fail closed: do not apply new independent-body schedule


def plan(shards: Iterable[Shard], b: Budget = Budget()) -> Schedule:
    caps = (b.fine, b.instanced, b.glint)
    if any(type(c) != int or not 0 <= c <= 4096 for c in caps):
        raise ValueError("absurd noninteger/negative fragment cap")
    if not (0 < b.aggregate_q8 <= b.instance_q8 <= b.fine_q8 and b.glint_q16 > 0):
        raise ValueError("nonmonotonic perceptual thresholds")

    must, fine, inst, glint = [], [], [], []
    mandatory_total = 0
    eligible_count = eligible_mass = total_count = total_mass = 0

    def keep(heap, cap, quality, shard, visible):
        if not cap:
            return
        # Lower ID wins exact ties. The caller supplies unique ID per shard.
        candidate = (quality, -shard.ident, visible, shard.mass_mg)
        if len(heap) < cap:
            heappush(heap, candidate)
        elif candidate > heap[0]:
            heapreplace(heap, candidate)

    for s in shards:
        if min(s.ident, s.projected_q8, s.glint_q16, s.mass_mg) < 0:
            raise ValueError("negative field")
        total_count += 1
        total_mass += s.mass_mg
        glow = s.glint_q16 >= b.glint_q16
        visible = s.mandatory or s.projected_q8 >= b.aggregate_q8 or glow
        if visible:
            eligible_count += 1
            eligible_mass += s.mass_mg
        if s.mandatory:
            mandatory_total += 1
            keep(must, b.fine, 0, s, visible)
            continue
        if s.projected_q8 >= b.fine_q8:
            keep(fine, b.fine, s.projected_q8, s, visible)
        if s.projected_q8 >= b.instance_q8:
            # Allow for candidates later consumed by the fine presentation tier.
            keep(inst, b.fine+b.instanced if b.instanced else 0, s.projected_q8, s, visible)
        if glow:
            # Independent optical lane, reserving candidates displaced by normal rendering.
            keep(glint, b.fine+b.instanced+b.glint if b.glint else 0, s.glint_q16, s, visible)

    overflow = mandatory_total > b.fine
    # A physical hard-cap overflow is never silently downgraded to visual-only:
    # Caller must preserve prior physical state or use a conservative parent proxy
    # for unresolved contacts; no partial result is applied.
    admitted: set[int] = set()

    def consume(heap, limit):
        nonlocal eligible_count, eligible_mass
        if limit <= 0:
            return ()
        result = []
        for _, neg_id, seen, mass in sorted(heap, reverse=True):
            ident = -neg_id
            if ident in admitted:
                continue
            admitted.add(ident)
            result.append(ident)
            if seen:
                eligible_count -= 1
                eligible_mass -= mass
            if len(result) == limit:
                break
        return tuple(result)

    dormant = (total_count-eligible_count, total_mass-eligible_mass)
    if overflow:
        return Schedule((), (), (), (eligible_count, eligible_mass),
                        dormant, mandatory_total, True)
    mandatory_ids = consume(must, b.fine)
    fine_ids = mandatory_ids + consume(fine, b.fine-len(mandatory_ids))
    inst_ids = consume(inst, b.instanced)
    glint_ids = consume(glint, b.glint)
    return Schedule(fine_ids, inst_ids, glint_ids,
                    (eligible_count, eligible_mass), dormant, mandatory_total, False)
