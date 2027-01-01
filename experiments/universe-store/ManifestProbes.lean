namespace ScopecheckManifest

theorem first : True := True.intro
theorem second : True := True.intro
theorem other : True ∧ True := And.intro first second
theorem poly (n : Nat) : n = n := Eq.refl n
theorem allTrue (_ : Nat) : True := first
theorem alsoTrue (_ : Nat) : True := second

axiom pack : (p : Prop) → p → Type
axiom idx : (n : Nat) → n = n → Type
axiom after : (p : Prop) → p → Nat → Type
axiom data : Nat → Type
axiom kind : (Nat → Prop) → Type
axiom a : Nat → Prop
axiom b : Nat → Prop
axiom fn : (Nat → True) → Type
axiom otherFn : (Nat → True) → Type
axiom container : ((Nat → Prop) → Type) → Type
axiom diff : (Nat → Prop) → Type

def propCase (x : pack True first) (_ : pack (True ∧ True) other) :
    pack True second := x
def natCase (x : idx 0 (poly 0)) (_ : idx 1 (poly 1)) :
    idx 0 (Eq.refl 0) := x
def ctorCase (x : idx 0 (Eq.refl 0)) (_ : idx 1 (Eq.refl 1)) :
    idx 0 (poly 0) := x
def afterCase (x : after True first 0) (_ : after True first 1) :
    after True second 0 := x
def partialCase (x : fn allTrue) (_ : otherFn allTrue) :
    fn alsoTrue := x
def dataCase (x : data 0) (_ : data 1) : data 0 := x
def typeCase (x : kind a) (_ : kind b) : kind a := x
def higherCase (x : container kind) (_ : container diff) : container kind := x

-- Both proofs inhabit True even when the preceding argument changes.
-- The wrong local differs only in that argument modulo proof irrelevance.
axiom markNat : Nat → True → Type
axiom markProp : Prop → True → Type

def markNatCase (x : markNat 0 first) (_ : markNat 1 first) :
    markNat 0 second := x
def markPropCase (x : markProp True first) (_ : markProp (True ∧ True) first) :
    markProp True second := x

end ScopecheckManifest
