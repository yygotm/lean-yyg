namespace ScopecheckProbe

structure FamilyBox (α : Type) (β : α → Type) where
  key : α
  value : β key

inductive Nested where
  | leaf : Nested
  | branch : FamilyBox Bool (fun _ => Nested) → Nested

axiom negativeDomain : FamilyBox Bool (fun _ => Nested → Bool) → Nested

inductive NestedContainer (α : Type) where
  | leaf : α → NestedContainer α
  | branch : FamilyBox Bool (fun _ => NestedContainer α) → NestedContainer α

inductive TransitiveNested where
  | branch : NestedContainer TransitiveNested → TransitiveNested

def FamilySignature (α : Type) := α → Prop

inductive AliasFamily (α : Type) : FamilySignature α where
  | intro (x : α) : AliasFamily α x

axiom aliasWrongConstructor (α : Type) : (x : Bool) → AliasFamily Bool x

def ForgetType (_ : Type) := Bool

inductive ErasedUniform (α : Type) where
  | mk : ForgetType (ErasedUniform α) → ErasedUniform α

axiom erasedWrongParameter (α : Type) : ForgetType (ErasedUniform Bool) → ErasedUniform α

inductive PairRose where
  | leaf : PairRose
  | branch : (Bool × PairRose) → PairRose

def pairRoseWeight : PairRose → Nat
  | .leaf => 0
  | .branch (_, child) => pairRoseWeight child + 1

theorem pairRoseEtaValid (pair : Bool × PairRose) :
    pairRoseWeight (.branch pair) = pairRoseWeight pair.2 + 1 := rfl

axiom pairRoseEtaChanged (pair : Bool × PairRose) :
    pairRoseWeight (.branch pair) = pairRoseWeight pair.2 + 2

inductive ChoiceTree where
  | leaf (value : Nat)
  | fork (left right : ChoiceTree)

noncomputable def chooseLeft (tree : ChoiceTree) : Nat :=
  ChoiceTree.rec (motive := fun _ => Nat) (fun value => value) (fun _ _ left _ => left) tree

theorem directRecursorValid : chooseLeft (.fork (.leaf 7) (.leaf 13)) = 7 := rfl
axiom directRecursorChanged : chooseLeft (.fork (.leaf 7) (.leaf 13)) = 13

inductive ConstructorTag (α : Type) where
  | left (value : α)
  | right (value : α)

theorem constructorTagValid (n : Nat) : ConstructorTag.left n = ConstructorTag.left n := rfl
axiom constructorTagChanged (n : Nat) : ConstructorTag.left n = ConstructorTag.right n

inductive ProofConstructor : Prop where
  | left
  | right

theorem differentProofConstructors : ProofConstructor.left = ProofConstructor.right := rfl

end ScopecheckProbe
