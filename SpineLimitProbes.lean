namespace ScopecheckLimit

set_option linter.defProp false

def relay (n : Nat) := n
def block (n : Nat) := relay (relay (relay (relay (relay (relay (relay (relay n)))))))
def deep (n : Nat) := block (block (block (block (block (block (block (block n)))))))

axiom useTwice (n : Nat) (left right : n = n) : n = n
axiom f : Nat → Nat
axiom tag : (Nat → Nat) → Nat

def repeated (p : 0 = 0) (_q : 1 = 1) : 0 = 0 :=
  useTwice (deep 0) p p

def viaEta (p : tag f = tag f) (_q : 1 = 1) : tag f = tag f :=
  useTwice (tag (fun n => f (deep n))) p p

def choose (b : Bool) : Nat → Nat → Nat → Nat :=
  if b then fun x _ _ => x else fun _ _ z => z

def viaBeta (p : 0 = 0) (_q : 1 = 1) : 0 = 0 :=
  useTwice (choose true (deep 0) 1 1) p p

end ScopecheckLimit
