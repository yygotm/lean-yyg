namespace ScopecheckTelescope

-- Keep definition values in the export for the mutation tests.
set_option linter.defProp false

def keep (n : Nat) (p : n = n) (_ : 1 = 1) : n = n := p

def throughLet (n : Nat) (p : 0 = 0) (bad : 1 = 1) : 0 = 0 :=
  let m : 0 = 0 := p
  let k : 0 = 0 := m
  let saved : 0 = 0 := k
  (fun (_ : Nat) => keep 0 saved bad) n

def tailType (n : Nat) := (n = n) → (1 = 1) → (n = n)

def throughAlias (_ : Nat) : tailType 0 :=
  fun p _ => p

axiom family (n : Nat) (proof : n = n) : Type
axiom witness (n : Nat) (p : n = n) (q : 1 = 1) : n = n
axiom produce (n : Nat) (p : n = n) (q : 1 = 1) : family n (witness n p q)

-- Recover the type of a proof application introduced by instantiating produce.
noncomputable def throughApplication (p : 0 = 0) (bad : 1 = 1) : family 0 p :=
  produce 0 p bad

-- The dependent domain and body both refer across the 24-entry chunk boundary.
def throughChunk (n : Nat) (p : n = n)
    (_a _b _c _d _e _f _g _h _i _j _k _l _m _o _q _r _s _t _u _v _w _x : Nat)
    (_y : n = n) (_bad : Nat) : n = n := p

def throughChunkEq (n : Nat) (p : 0 = 0)
    (_a _b _c _d _e _f _g _h _i _j _k _l _m _o _q _r _s _t _u _v _w _x : Nat)
    (_y : n = n) (_bad : 1 = 1) : 0 = 0 := p

end ScopecheckTelescope
