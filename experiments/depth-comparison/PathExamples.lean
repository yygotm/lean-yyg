namespace PathExamples
set_option linter.defProp false

structure Pair (α : Type u) where
  first : α
  second : α

structure Holder (α : Type u) where
  front : Pair α
  back : Pair α

structure Cover (α : Type u) where
  inside : Holder α
  spare : Holder α

def pack (x y : α) : Holder α := ⟨⟨x, y⟩, ⟨y, x⟩⟩
def cover (x y : α) : Cover α := ⟨⟨⟨x, y⟩, ⟨y, x⟩⟩, ⟨⟨y, x⟩, ⟨x, y⟩⟩⟩

def first : (pack true false).front.first = true := rfl
def last : (pack false true).back.second = false := rfl
def nested : (cover true false).inside.back.first = false := rfl
def under (x y : α) : (cover x y).spare.back.second = y := rfl
def lifted : (cover Nat Bool).inside.front.first = Nat := rfl
end PathExamples
