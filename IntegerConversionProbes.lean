import Init

namespace ScopecheckProbe

theorem smallBound (n : Nat) (h : n < 2 ^ 7) : (n : Int) ≤ 127 := by omega
theorem int32Bound (n : Nat) (h : n < 2 ^ 31) : (n : Int) ≤ 2147483647 := by omega
theorem uintBound (n : UInt32) (h : 65536 ≤ n.toNat) : (n.toNat : Int) ≥ 57344 := by omega

axiom int32BoundChanged (n : Nat) (h : n < 2 ^ 31) : (n : Int) ≤ 2147483646
axiom uintBoundChanged (n : UInt32) (h : 65536 ≤ n.toNat) : ¬ ((n.toNat : Int) ≥ 57344)

theorem natOffsetValid (n : Nat) :
    n + 1201 = (n + 1200) + 1 := rfl

axiom natOffsetChanged (n : Nat) : n + 1201 = (n + 1200) + 2

theorem natOffsetHugeValid (n : Nat) :
    n + 100000000000000000001 = (n + 100000000000000000000) + 1 := rfl

theorem natShiftHugeValid : Nat.shiftRight 42 100000000000000000001 = 0 := rfl
axiom natShiftHugeChanged : Nat.shiftRight 42 100000000000000000001 = 1

theorem natMulStepValid (n : Nat) : Nat.mul n 1201 = Nat.add (Nat.mul n 1200) n := rfl
axiom natMulStepChanged (n : Nat) : Nat.mul n 1201 = Nat.add n (Nat.mul n 1200)

theorem natSubStepValid (n : Nat) : Nat.sub n 1201 = Nat.pred (Nat.sub n 1200) := rfl
axiom natSubStepChanged (n : Nat) : Nat.sub n 1201 = Nat.pred (Nat.sub n 1201)

end ScopecheckProbe
