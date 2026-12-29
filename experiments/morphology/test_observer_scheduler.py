import random
import tracemalloc
import unittest
from observer_scheduler import Budget, Shard, plan


class SchedulerTests(unittest.TestCase):
    def test_gameplay_first_and_independent_subpixel_glint(self):
        r = plan([
            Shard(0, 0, 0, 10, True),
            Shard(1, 1024, 0, 20),
            Shard(2, 1, 9000, 3),
            Shard(3, 1, 0, 4),
            Shard(4, 160, 0, 5),
        ], Budget(2, 1, 1))
        self.assertEqual((r.fine, r.instanced, r.glints), ((0, 1), (), (2,)))
        self.assertEqual((r.aggregate, r.dormant), ((1, 5), (1, 4)))

    def test_tie_order_and_bounded_disjoint_spill(self):
        shards = [Shard(n, 1000, 8000, 4) for n in range(10)]
        b = Budget(2, 2, 2)
        a = plan(shards, b)
        random.Random(77).shuffle(shards)
        self.assertEqual(a, plan(shards, b))
        self.assertEqual((a.fine, a.instanced, a.glints, a.aggregate),
                         ((0, 1), (2, 3), (4, 5), (4, 16)))

    def test_physics_overflow_fails_closed(self):
        r = plan((Shard(i, 0, 0, 5, True) for i in range(33)), Budget())
        self.assertTrue(r.fallback_required)
        self.assertEqual((r.fine, r.mandatory_total, r.aggregate), ((), 33, (33, 165)))

    def test_dormant_input_memory_proportional_to_caps(self):
        tracemalloc.start()
        a = plan(Shard(n, 0, 0, 3) for n in range(100_000))
        peak = tracemalloc.get_traced_memory()[1]
        tracemalloc.stop()
        self.assertEqual(a.dormant, (100_000, 300_000))
        self.assertLess(peak, 16_000)

    def test_zero_budget_holds_aggregate(self):
        p = plan([Shard(1,1000,5000,100)], Budget(0,0,0))
        self.assertEqual(p.aggregate, (1,100))
        self.assertEqual((p.fine,p.instanced,p.glints), ((),(),()))


if __name__ == '__main__':
    unittest.main()
