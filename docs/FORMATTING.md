# C Library Code and Formatting Rules

Rules for writing a small, self-contained C library made of one header and one source file. In this document
the library is called `lib`. Its files are `lib.h` and `lib.c`, its lowercase prefix is `lib_` and its uppercase
prefix is `LIB_`. Substitute the real library's name and prefix everywhere.

Follow these rules exactly. When something isn't covered, follow the closest rule here instead of inventing
a new style.

---

## 1. Language and dependency constraints

- **C23.** Never use variable-length arrays (VLAs). No compiler extensions. If a platform needs special
  handling, keep it to a minimal `#if` branch.
- **Only C standard library headers** (`<stdio.h>`, `<stdlib.h>`, `<string.h>`, `<stddef.h>`, `<stdint.h>`, ...).
  Include standard headers with angle brackets `< >`, never quotes. The library's own header is the only quoted
  include.
- The whole implementation lives in `lib.c`. Nothing else is needed to build it.
- No global or static mutable state. Only `constexpr static` data is allowed at file scope (`static const` if
  it can't be `constexpr`), which keeps the library thread-safe. The game itself has two exceptions: the
  global structs `settings` and `input`, declared `extern` in their headers, which any file may read.
- It must compile with no warnings under
  `gcc -std=c23 -pedantic -Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Wvla`.

## 2. API conventions (optional)

These are recommended patterns, not requirements. Use the ones that fit the library being written, and only
when they apply. The library's own specification always takes precedence.

- Functions that can fail **may** return an `int` status code, where `LIB_SUCCESS` is `0` and each failure
  case has its own nonzero value.
- Those status codes **may** be declared in the header as a single anonymous `enum`, with `LIB_SUCCESS = 0`
  first.
- If the library has status codes, it **may** provide a function such as `const char* lib_error(int status)`
  that returns a short message (one simple sentence at most) for each code, and `"unknown status code"` for
  anything else.
- If the library allocates memory and returns it to the caller, it **may** provide a matching free function
  (for example `void lib_free(...)`) for the caller to use.
- Where it applies, output parameters **may** be set to a defined "empty" value (`0` / `nullptr`) on every
  failure path. A function that fails should free everything it allocated.
- Limits the user might want to change **may** be macros in the header, each wrapped in `#ifndef` so the user
  can override them:
  ```c
  #ifndef LIB_MAXIMUM_SIZE
  #define LIB_MAXIMUM_SIZE ((size_t)1073741824u)
  #endif
  ```
  If you add such a limit, size arithmetic must not overflow even if a user sets it absurdly high (for
  example to `UINT64_MAX`). Do the arithmetic in checked 64-bit math and compare against `SIZE_MAX`.

## 3. Comments

- **There are no comments** in either file, except for:
  - the file banner at the top of each file:
    ```c
    /*
     *   Source [lib.c]
     */
    ```
    (`Header [lib.h]` in the header),
  - the section banners in `lib.c` (same shape, three spaces before the title):
    ```c
    /*
     *   API
     */
    ```
    and `Internal`,
  - the header guard's closing comment: `#endif /* LIB_HEADER_GUARD */`.
- Do not add explanatory, TODO, or trailing comments anywhere.

## 4. File structure

### 4.1 Source file (`lib.c`), in this order

1. One empty line, then the file banner, then one empty line.
2. **Includes**: the library's own header (`"lib.h"`) first, then the standard headers in alphabetical order.
3. **Constants**, as `constexpr static` objects. All of them go here, at the top:
   ```c
   constexpr static uint32_t LIB_MAX_DIMENSION = 0x7FFFFFFFu;
   constexpr static uint32_t LIB_READ_BUFFER_SIZE = 65536u;
   constexpr static uint32_t LIB_HASH_BITS = 15u;
   constexpr static uint32_t LIB_HASH_SIZE = 1u << LIB_HASH_BITS;
   ```
   Function-like macros are covered in 4.1.1.
4. **`constexpr static` tables.** Multi-line tables come first. Then come groups of one-line tables, with blank
   lines between groups:
   ```c
   constexpr static uint8_t lib_signature[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
   constexpr static uint16_t lib_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, ... };
   ```
5. **Type definitions**: `typedef struct { ... } lib_name;`, one blank line between each. One member per
   line, with no initializers or comments.
6. **Prototypes of every `static` function**: one per line, **without parameter names**:
   ```c
   static uint32_t lib_read_u32(const uint8_t*);
   static void lib_write_u32(uint8_t*, uint32_t);
   static FILE* lib_open_file(const char*, const char*);
   ```
7. The `API` section banner, then **the public function implementations**, in the same order as in the header.
8. The `Internal` section banner, then **the static function implementations**, in exactly the same order as
   their prototypes in step 6.
9. The file ends with the last function's `}`, a newline, then one empty line.

Each section is separated from the next by one blank line.

#### 4.1.1 Constants vs. function-like macros

- **Constants** define a value (a number or a constant expression). They are `constexpr static`, not macros,
  and always go in the constants section at the top of the source file (step 3). Use a `#define` for a value
  only where `constexpr` can't work: a limit the user can override (section 2), or a value that an `#if` needs.
- **Function-like macros** take arguments and act like small inline functions. They **may** go among the
  static function implementations, for example just above the function that uses them, wherever that is
  reasonable. They may also go at the top with the constants. Either is fine; it's the author's choice:
  ```c
  #define LIB_PACK(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))
  #define LIB_U16(p) ((unsigned)(((unsigned)(p)[0] << 8) | (p)[1]))
  
  static int lib_convert_row(const lib_state* const s, const uint8_t* const row, const uint32_t count, uint32_t* const dst)
  ```
  A group of these is placed between two functions at column 0. It has one blank line before it and one
  after, the same as a function. Wrap every macro parameter and the whole body in parentheses.

### 4.2 Header file (`lib.h`), in this order

1. One empty line, then the file banner, then one empty line.
2. The header guard `#ifndef LIB_HEADER_GUARD` / `#define LIB_HEADER_GUARD`.
3. The standard includes the header needs (for example `<stddef.h>`, `<stdint.h>`).
4. User-overridable configuration macros, if any, each wrapped in `#ifndef`/`#endif` (see section 2).
5. Public enums, if any (for example the status-code `enum` from section 2), one enumerator per line,
   trailing comma allowed.
6. Public function declarations, **with** parameter names (unlike the static prototypes in the source file).
7. `#endif /* LIB_HEADER_GUARD */`, then one empty line.

### 4.3 Line endings

Use one line-ending style per file and keep it when editing. Never mix line endings within a file.

## 5. Naming and declarations

- Every identifier is prefixed: `lib_` for functions, types and tables; `LIB_` for constants, macros and
  enumerators. Use `snake_case` for functions, variables and tables and `UPPER_SNAKE_CASE` for constants, macros
  and enumerators.
- **Anything that can be `static` must be `static`**: every function and file-scope object that isn't declared in
  the header.
- **Anything that can be `constexpr` must be `constexpr`**: every named constant and every constant table.
- Write `constexpr static`, in that order, never `static constexpr`.
- **Anything that can be `const` must be `const`**: locals, parameters (including ones passed by value), pointers
  as well as what they point to, and struct members that are only set when the struct is initialized. A `const`
  on the parameter itself goes in the definition only, since it means nothing in a prototype:
  ```c
  static uint32_t lib_checksum(const uint8_t*, size_t);
  
  static uint32_t lib_checksum(const uint8_t* const data, const size_t size)
  ```
- **A struct initialized with a brace-enclosed list must use designated initializers**, including nested structs
  and compound literals: `{ .x = 1, .y = 0 }`, never `{ 1, 0 }` or `{ 0 }`. Members that aren't named are zeroed.
  Arrays are still initialized by position.
- Types are anonymous structs typedef'd to `lib_name`. The one exception is an **opaque handle**, a type whose
  contents the user shouldn't see. It's declared in the header as `typedef struct lib_name lib_name;` and
  defined (`struct lib_name { ... };`) only in the source file.
- The pointer `*` attaches to the type: `uint8_t* row`, `const lib_state* s`, `uint32_t** out_data`.
- **Every local variable is initialized where it is declared**:
  - scalars `= 0` (or another meaningful value), pointers `= nullptr`, arrays `= { 0 }`, structs
    `= { .member = value }`;
  - in a list, every name gets its own initializer: `unsigned depth = 0, mode = 0, flags = 0;`.
- Declare locals at the **top of their block** (function body, or the top of a loop or `if` body), before any
  statements.
- Don't follow an initialized declaration with a `memset` of the same variable. Use `memset` only for memory you
  didn't just declare (caller buffers, struct members, heap memory).

## 6. General expression style

- Unsigned integer constants use the `u` suffix (`8u`, `0xFFu`, `65536u`). Hex digits are uppercase.
- Allocations are cast to the target type: `(uint8_t*)malloc(size)`, `(lib_state*)calloc(1, sizeof(*s))`.
- `sizeof` always has parentheses: `sizeof(*s)`, `sizeof(header)`.
- Spaces after `if`/`for`/`while`/`switch` and after commas, and around binary operators. No space inside
  parentheses. Brace initializers have inner spaces: `{ 0 }`, `{ 0x78, 0x9C }`.
- When functions return status codes, check each one right away:
  ```c
  status = lib_read_header(s);
  
  if (status != LIB_SUCCESS) {
  	return status;
  }
  ```
- Closely related simple assignments may share a line (`r = p[0]; g = p[1]; b = p[2];`). Use this sparingly.
  Control statements never share a line with anything else.

## 7. Indentation and whitespace

- Indent with **tabs** only.
- **Never align anything vertically.** Don't pad with extra spaces to line up types, names, `=`, values, braces
  or anything else with the lines around it. Use a single space, so that renaming something never means
  re-spacing its neighbors.
- A continued line (a long parameter list or a long `if` condition) is indented **one tab** deeper than the
  line it continues:
  ```c
  static void lib_get_region(const unsigned index, const uint32_t width, const uint32_t height,
  	uint32_t* const x0, uint32_t* const y0, uint32_t* const out_width, uint32_t* const out_height)
  ```
- **Every blank line inside a function contains exactly as many tabs as the indentation level at that
  point.** A blank line inside a block at depth 3 is `\t\t\t`. Blank lines outside functions are empty.
- No trailing whitespace on non-blank lines.
- Never two blank lines in a row.

## 8. Functions

- The return type and name go on one line. The opening `{` goes **on its own line** at column 0, and so does
  the closing `}`.
- Exactly one blank line between functions.
- Inside a function body there is **no blank line directly after `{` or directly before `}`**.

## 9. Control statements (`if`, `else`, `for`, `while`, `do`, `switch`)

### 9.1 Braces and bodies

- The opening brace goes at the end of the header line: `if (x) {`, `for (...) {`, `while (...) {`,
  `do {`, `switch (x) {`.
- **The body always goes on its own lines, even if it is a single statement.** Never `if (x) { return y; }`.
- Braces are always used, even around a one-statement body.
- **No empty loop bodies.** Rewrite `for (i = n; cond; i--) {}` as an initialization plus a `while` loop with
  a real body:
  ```c
  count = LIB_MAX_CODES;
  
  while (count > 1 && lengths[count - 1] == 0) {
  	count--;
  }
  ```
- Use `for (;;)` for an infinite loop.
- `do` loops close with `} while (cond);` on one line.

### 9.2 `else` / `else if`

`else` and `else if` **never share a line with the closing `}`**. The `}` goes on its own line, then a
(tabbed) blank line, then `else` at the same indentation:

```c
	if (status == LIB_SUCCESS) {
		*out_data = data;
	}
	
	else {
		free(data);
	}
```

### 9.3 Blank lines around control statements

Blank lines inside a function body are used **only** to set off control statements:

- **One blank line before** every `if`/`for`/`while`/`do`/`switch`, unless it is the first thing in its block
  (directly after a `{`, a `case (...): {` or a goto label).
- **One blank line after** the whole statement (including its `else` chain), unless it is the last thing in
  its block (directly before a `}` or `} break;`).
- One blank line between a `}` and a following `else` / `else if` (see 9.2).
- **No other blank lines** inside functions. Declarations, assignments and calls in a row are not separated.
  A declaration block gets a blank line after it only when the next statement is a control statement.

```c
	uint8_t header[8] = { 0 };
	int status = 0;
	status = lib_read_exact(s->file, header, sizeof(header));
	
	if (status != LIB_SUCCESS) {
		return status;
	}
	
	for (;;) {
		if (!s->have_pending) {
			status = lib_next_record(s);
			
			if (status != LIB_SUCCESS) {
				return status;
			}
		}
		
		s->have_pending = 0;
		...
	}
```

## 10. `switch` statements

- Every `case` value is **wrapped in parentheses**: `case (LIB_MODE_FAST):`, `case (0):`. `default:` has none.
- **Every case body that ends in `break;` is a brace scope, with `break;` after the closing brace on the same
  line**: `} break;`. A bare `break;` line never appears inside a `switch`.
- A case whose body ends in `return` (no `break`) is written as a single line without braces:
  `default: return LIB_INVALID_MODE;`. This applies in both styles below.
- A case with an empty body still gets its scope (`case (0): {` / `} break;`, or `{ }` in the inline style).

### 10.1 Inline style

Use this only if **every** case body in the switch fits reasonably on one line (one short statement, no
control flow). Each case is one line. There are no blank lines between cases:

```c
	switch (status) {
		case (LIB_SUCCESS): { return "success"; } break;
		case (LIB_OUT_OF_MEMORY): { return "out of memory"; } break;
		case (LIB_FILE_OPEN_FAILED): { return "failed to open file"; } break;
		case (LIB_INVALID_HEADER): { return "invalid header"; } break;
		default: { return "unknown status code"; } break;
	}
```

### 10.2 Multi-line style

If **any** case body doesn't fit on one line, **all** case bodies go on new lines. Each case is
`case (X): {`, then its body one tab deeper, then `} break;` at the case's indentation. Cases are separated by
one (tabbed) blank line, and the usual control-statement blank-line rules apply inside each case body:

```c
	switch (s->mode) {
		case (LIB_MODE_A): {
			if (s->length != 2) {
				return LIB_INVALID_LENGTH;
			}
		} break;
		
		case (LIB_MODE_B): {
			if (s->length != 6) {
				return LIB_INVALID_LENGTH;
			}
			
			s->flags = 1;
		} break;
		
		default: return LIB_INVALID_MODE;
	}
```

## 11. Preprocessor directives

- At file scope (macros, include guards, includes) directives start at **column 0**.
- **Inside a function, `#if` / `#else` / `#endif` are indented with tabs to the level of the code they are
  in**, like a statement:
  ```c
  	bytes = (uint64_t)width * (uint64_t)height * 4u;
  	
  	#if SIZE_MAX < UINT64_MAX
  	if (bytes > (uint64_t)SIZE_MAX) {
  		return LIB_TOO_LARGE;
  	}
  	#endif
  	
  	if (bytes > (uint64_t)(LIB_MAXIMUM_SIZE)) {
  ```
- When `#if` / `#endif` wraps a single control statement, the directives belong to that statement. The
  blank lines go **outside** the `#if` and `#endif`, never between a directive and the statement it wraps.
- Guard comparisons that are always true or always false on some platforms with a preprocessor condition (for
  example `#if SIZE_MAX < UINT64_MAX`). This avoids `-Wtype-limits` warnings.

## 12. `goto` labels

- `goto` is used only for a single cleanup label (for example `done:`) in a function that frees several
  resources.
- The label goes at **column 0**, directly above the statement it labels, with no blank line between them.
  The blank line that would precede that statement goes **above the label** and is tabbed to the function
  body's indentation:
  ```c
  	status = s->out.status;
  	
  done:
  	if (status == LIB_SUCCESS) {
  ```
