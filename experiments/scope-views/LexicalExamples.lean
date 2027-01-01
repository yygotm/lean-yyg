namespace LexicalExamples

universe u v
set_option linter.defProp false

def carry (α : Type u) (x : α) (p : x = x) : x = x := p

def direct (α : Type u) (x y : α) (ok : x = x) (_bad : y = y) : x = x :=
  carry α x ok

def nested (α : Type u) (x y : α) (ok : x = x) (_bad : y = y) : x = x :=
  carry α x (carry α x ok)

def binder (α : Type u) (x : α) (f : (z : α) → z = z) : x = x :=
  carry α x (f x)

def hold (α : Type u) (β : Type v) (f : α → β) (x : α) : β := f x

def crossed (α : Type u) (β : Type v) (f : α → β) (x : α) : β :=
  hold α β f x

def underPi (α : Type u) (x y : α) (ok : ∀ _ : α, x = x) (_bad : ∀ _ : α, y = y) :
    ∀ _ : α, x = x :=
  @id (∀ _ : α, x = x) ok

end LexicalExamples
