-- -title : Declarations and storage description : Variables, constants, initializers,
    imports and compile - time storage.navigation : title : Declarations and storage-- -

#Declarations and storage

        ##Variables

```zlang<type><name>[=<expression>];
```

    A declaration introduces a compile -
    time symbol.Its name is never emitted as a string.Generated C uses the same source identifier
        when it is available;
otherwise it appends a numeric
        suffix.Sibling scopes may reuse a source name without colliding in generated C.

    Scalars without an initializer are zero -
    initialized.Strings without an initializer are the empty
        string.An initializer must have the exact declared
            type.

`auto` replaces the declared type when the declaration has an initializer.The compiler resolves the
                initializer type before storage planning;
the emitted C always uses the concrete type.A native generic argument may also be inferred :

```zlang auto value = query();
result_type<auto, status_code> result = query();
```

    An `auto` declaration without an initializer is rejected.

    ##Arrays and strings with capacity

```zlang array[4] int32 values = {1, 2, 3};
string[32] greeting = prefix + " tour";
```

    An unbounded array is `ZLANG3001`.An empty inferred array is also rejected with `ZLANG3001`
        .An initializer longer than the declared capacity is `ZLANG3003`.An explicit capacity that
            exceeds the initializer is reported as `ZLANG3002`,
    a warning that does not stop compilation.

    A variable string concatenation
        requires explicit
    capacity.The compiler reserves a fixed backing buffer and
    copies the views into
        it.Overflow traps with `ZLANG_TRAP_CAPACITY` instead of growing the buffer.When every
            operand is a literal,
    the compiler folds the expression into one emitted literal
        .

    ##Scope

        A name is visible from its declaration to the end of the enclosing block
        .Shadowing is not allowed.Redeclaring a visible name in an inner block is `ZLANG2005`; redeclaring it in the same scope is `ZLANG2002`. Assignment to a `const` declaration is rejected.

## Storage plan

Every variable declaration states its storage explicitly. `auto` infers only the type.

- `stack` emits automatic C storage. A value above `ZLANG_DEFAULT_STACK_LIMIT` is an error.
- `static` emits program-lifetime storage with internal linkage.
- `static("name")` emits a slot in a named, homogeneous static container shared across the final
  program. Different exact types or extents need different container names.
- `concurrent static` and `concurrent static("name")` emit per-thread storage where the target supports TLS.
- `heap` emits runtime-owned storage. Scalars use a handle; arrays allocate one heap block with
  inline scalar, enum or string elements and release the block once. `heap T b = move a;` transfers
  the handle to `b`, marks `a` moved-from and leaves a single release at the owning exit path.
  Reassigning `a` restores it. `array[N] heap T` declares owning element slots: each integer, enum
  or bounded string slot owns a separate allocation, `slot[i] = move value` transfers ownership for
  scalars, and the array cleanup releases every live slot. A `heap array[N] heap T` combines a
  heap-allocated array object with owning element slots; cleanup releases slots first, then the
  array block. Nested ranks remain unsupported.

Arrays keep their extents in generated macros and use typed getters and setters for checked access. Only referenced helpers are emitted.

## Imports

```zlang
import { write } from "@std/io";
import{base} from "@lib/config";
```

        Imports activate standard functions by name.Standard domains use canonical `@std /
        <domain>` specifiers.User modules use relative
            paths or `@alias / ...` paths declared in `zlang.yaml`
                                   .Each imported function activates one macro in generated
                                       C.Legacy bare -
                         domain imports such as `"random"` are rejected,
    as are cyclic imports and paths that escape the module root.
