use std::mem::MaybeUninit;

#[repr(C)]
struct Level {
    kind: u32,
    _polymorphic: u8,
    sort: u8,
    _padding: MaybeUninit<[u8; 2]>,
    a: u32,
    b: u32,
}

#[derive(Clone, Copy, PartialEq, Eq)]
struct Power {
    parameter: u32,
    offset: u32,
}

struct Form {
    floor: u32,
    powers: [Power; 16],
    len: usize,
}

impl Form {
    fn new() -> Self {
        Self {
            floor: 0,
            powers: [Power { parameter: 0, offset: 0 }; 16],
            len: 0,
        }
    }

    fn parameter(&mut self, name: u32, offset: u32) -> Option<()> {
        self.floor = self.floor.max(offset);
        for power in &mut self.powers[..self.len] {
            if power.parameter == name {
                power.offset = power.offset.max(offset);
                return Some(());
            }
        }
        *self.powers.get_mut(self.len)? = Power { parameter: name, offset };
        self.len += 1;
        Some(())
    }

    fn equivalent(&self, right: &Self) -> bool {
        self.floor == right.floor
            && self.len == right.len
            && self.powers[..self.len].iter().all(|p| right.powers[..right.len].contains(p))
    }
}

// In a max-plus form every universe parameter ranges independently over
// nonnegative integers. The form is determined by each parameter's greatest
// offset and its minimum value when all parameters are zero.
fn normalize(levels: &[Level], root: u32, remaining: &mut u32) -> Option<Form> {
    let mut form = Form::new();
    let mut stack = [(0u32, 0u32); 64];
    stack[0] = (root, 0);
    let mut used = 1;
    while used > 0 {
        *remaining = remaining.checked_sub(1)?;
        used -= 1;
        let (id, offset) = stack[used];
        let level = levels.get(id as usize)?;
        match level.kind {
            0 => form.floor = form.floor.max(offset),
            1 => {
                stack[used] = (level.a, offset.checked_add(1)?);
                used += 1;
            }
            3 if level.b == 0 => form.floor = form.floor.max(offset),
            2 | 3 => {
                // An imax with an always-positive right operand is max.
                if level.kind == 3 && levels.get(level.b as usize)?.sort != 1 {
                    return None;
                }
                *stack.get_mut(used + 1)? = (level.b, offset);
                stack[used] = (level.a, offset);
                used += 2;
            }
            4 => form.parameter(level.a, offset)?,
            _ => return None,
        }
    }
    Some(form)
}

/// The caller supplies an immutable live array of checker level records.
/// Returns the exact comparison, or -1 for an unsupported expression.
#[no_mangle]
unsafe extern "C" fn scopecheck_universe_form(
    levels: *const Level,
    length: usize,
    a: u32,
    b: u32,
    budget: u32,
    visits: *mut u32,
) -> i32 {
    let levels = unsafe { std::slice::from_raw_parts(levels, length) };
    let mut remaining = budget;
    let compared = normalize(levels, a, &mut remaining)
        .and_then(|left| normalize(levels, b, &mut remaining).map(|right| left.equivalent(&right)));
    unsafe { *visits = budget - remaining };
    compared.map(i32::from).unwrap_or(-1)
}
