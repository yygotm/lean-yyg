namespace Branches
set_option linter.defProp false

inductive Forest (α : Type u) where
  | done
  | fork (first second : α) (tail : Forest α)

def select (xs : Forest α) (empty : β) (f : α → α → Forest α → β) : β :=
  Forest.casesOn (motive := fun _ => β) xs empty f

noncomputable def getSwapped (xs : Forest Bool) (f : Bool → Bool → Bool) : Bool :=
  Forest.rec (motive := fun _ => Bool) false (fun a b _ _ => f b a) xs

noncomputable def fromTail (xs : Forest Bool) : Bool :=
  Forest.rec (motive := fun _ => Bool) false (fun _ _ _ r => r) xs

def leaf : select (.done : Forest Bool) true (fun a _ _ => a) = true := rfl
def fst : select (.fork true false .done) false (fun a _ _ => a) = true := rfl
def snd : select (.fork true false .done) true (fun _ b _ => b) = false := rfl
def from3 (_ _ : Bool) (t : Forest Bool) := select t true (fun a _ _ => a)
def tail : select (.fork true false (.fork false true .done)) true from3 = false := rfl
def swapped : getSwapped (.fork true false .done) (fun x _ => x) = false := rfl
def recursive : fromTail (.fork true true (.fork false true .done)) = false := rfl
def poly : select (.fork Bool Nat .done) false (fun _ _ _ => true) = true := rfl
def binary : Bool.casesOn (motive := fun _ => Bool) true true false = false := rfl
end Branches
