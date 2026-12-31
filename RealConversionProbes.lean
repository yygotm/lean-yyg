import Mathlib.Basic.Real.Basic

namespace ScopecheckProbe

def leftArg (x : ℝ) := x
def rightArg (x : ℝ) := (fun y : ℝ => y) x

theorem addPowValid (x y : ℝ) (n : Nat) :
    (leftArg x + y) ^ n = (rightArg x + y) ^ n := rfl

axiom addPowChanged (x y : ℝ) (n : Nat) :
    (leftArg x + y) ^ n = (y + rightArg x) ^ n

@[instance_reducible] def takeLeft : HAdd ℝ ℝ ℝ := ⟨fun x _ => x⟩
@[instance_reducible] def takeLeftAgain : HAdd ℝ ℝ ℝ := ⟨fun x _ => leftArg x⟩
@[instance_reducible] def takeRight : HAdd ℝ ℝ ℝ := ⟨fun _ y => y⟩

theorem instanceValid (x y : ℝ) :
    @HAdd.hAdd ℝ ℝ ℝ takeLeft x y = @HAdd.hAdd ℝ ℝ ℝ takeLeftAgain x y := rfl

axiom instanceChanged (x y : ℝ) :
    @HAdd.hAdd ℝ ℝ ℝ takeLeft x y = @HAdd.hAdd ℝ ℝ ℝ takeRight x y

def repeatLeft (x : ℝ) : ℝ := nsmulRec 600 (leftArg x)
def repeatRight (x : ℝ) : ℝ := nsmulRec 600 (rightArg x)

theorem iterationValid (x _y : ℝ) : repeatLeft x = repeatRight x := rfl

axiom iterationChanged (x y : ℝ) : repeatLeft x = repeatRight y

end ScopecheckProbe
