namespace ScopecheckProbe

universe u0 u1 u2 u3 u4 u5 u6 u7 u8 u9
set_option linter.checkUnivs false

def wideGuardValid
    (X : Sort (max (imax (max u0 u1) (max u2 u3)) (max u4 (max u5 (max u6 (max u7 (max u8 u9))))))) :
    Sort (max (max u9 (max u7 (max u5 (max u8 (max u6 u4))))) (imax (max u1 u0) (max u3 u2))) := X

axiom wideGuardChanged
    (X : Sort (max (imax (max u0 u1) (max u2 u3)) (max u4 (max u5 (max u6 (max u7 (max u8 u9))))))) :
    Sort (max (max (u9 + 1) (max u7 (max u5 (max u8 (max u6 u4))))) (imax (max u1 u0) (max u3 u2)))

def wideOffsetValid
    (X : Sort ((max (imax u0 u1) (max u2 (max u3 (max u4 (max u5 (max u6 (max u7 (max u8 u9)))))))) + 1)) :
    Sort (max ((imax u0 u1) + 1) ((max u2 (max u3 (max u4 (max u5 (max u6 (max u7 (max u8 u9))))))) + 1)) := X

axiom wideOffsetChanged
    (X : Sort ((max (imax u0 u1) (max u2 (max u3 (max u4 (max u5 (max u6 (max u7 (max u8 u9)))))))) + 1)) :
    Sort (max ((imax u1 u0) + 1) ((max u2 (max u3 (max u4 (max u5 (max u6 (max u7 (max u8 u9))))))) + 1))

opaque TaggedFamily.{u} (_ : Sort u) (_ : Nat) : Type := Nat

theorem taggedValid : TaggedFamily.{max u0 u1} PUnit.{max u0 u1} 0 =
    TaggedFamily.{max u1 u0} PUnit.{max u1 u0} 0 := rfl

axiom taggedChanged : TaggedFamily.{max u0 u1} PUnit.{max u0 u1} 0 =
    TaggedFamily.{max u0 (u1 + 1)} PUnit.{max u0 (u1 + 1)} 0

def compilerGroupBase : Nat := 0
def compilerGroupAlias : Nat := compilerGroupBase

def dependentTail (α : Sort u0) (family : α → Sort u1) (a : α) : Sort (imax u1 u1) :=
  family a → family a

def useDependentTail (α : Sort u0) (family : α → Sort u1) (a : α) : dependentTail α family a :=
  fun item => item

def applyDependentTail (α : Sort u0) (family : α → Sort u1) (a _b : α) (item : family a) : family a :=
  useDependentTail α family a item

def affineLevelsValid (X : Sort (max (u0 + 1) (u1 + 2))) :
    Sort (max (max (u1 + 2) 1) (u0 + 1)) := X

axiom affineLevelsChanged (X : Sort (max (u0 + 1) (u1 + 2))) :
    Sort (max (max (u1 + 1) 1) (u0 + 1))

end ScopecheckProbe
