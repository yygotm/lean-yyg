import Init

namespace ScopecheckProbe

theorem emptyBytesValid : "".toByteArray = ByteArray.empty := rfl
axiom emptyBytesChanged : "".toByteArray = "a".toByteArray

theorem utf8BytesValid : "é\x00🦉".toByteArray.data =
    Array.mk [UInt8.ofNat 195, UInt8.ofNat 169, UInt8.ofNat 0, UInt8.ofNat 240,
      UInt8.ofNat 159, UInt8.ofNat 166, UInt8.ofNat 137] := rfl

axiom utf8BytesChanged : "é\x00🦉".toByteArray.data =
    Array.mk [UInt8.ofNat 195, UInt8.ofNat 169, UInt8.ofNat 0, UInt8.ofNat 240,
      UInt8.ofNat 159, UInt8.ofNat 166, UInt8.ofNat 138]

end ScopecheckProbe
