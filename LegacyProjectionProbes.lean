set_option linter.defProp false

namespace ScopecheckLegacyProjection

def proofField (_h : ∃ _ : True, True) : True := True.intro
def invalidDataField (_h : ∃ _ : Nat, True) : Nat := 0
def invalidDependentProofField (_h : ∃ n : Nat, n = Nat.zero) : True := True.intro

inductive Indexed : Nat → Type where
  | mk (n value : Nat) : Indexed (n + 1)

def indexedField (n : Nat) (_x : Indexed n) : Nat := 0

end ScopecheckLegacyProjection
