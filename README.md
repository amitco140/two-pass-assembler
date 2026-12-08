# Two-pass assembler in C

A command-line assembler for an educational 32-bit instruction set. It translates `.as` source files into a textual object file containing machine-code and data bytes. It also expands macros, resolves labels, and reports source errors. This was built as a two-person project for the Open University’s Systems Programming Laboratory (20465).

## The target computer

The course defines a fictional processor with 32 general-purpose, 32-bit registers (`$0` through `$31`) and 32 MiB of byte-addressable memory. Addresses are 25 bits wide. Each machine instruction occupies four bytes, stored in little-endian order, so the least significant byte goes at the lowest address. The assembler places the first instruction at byte address 100 and lays out the data after the instruction stream. It emits machine code for this architecture. Executing that code is outside the project's scope.

Each instruction starts with a six-bit opcode. The remaining bits are interpreted according to its format.

| Format | Fields after the opcode | Examples |
| --- | --- | --- |
| R | Three five-bit register fields, a five-bit function selector, and six unused bits. Some instructions use only two registers. | `add`, `and`, `move` |
| I | Two five-bit register fields and a 16-bit immediate. For a conditional branch, the immediate stores the byte offset from the branch instruction to its target. | `addi`, `lw`, `bne` |
| J | One bit selects register or address mode, followed by a 25-bit operand field. | `jmp`, `la`, `call`, `hlt` |

For example, `bne $1,$0,DONE` compares two registers and branches if they differ. If `DONE` is defined later, the first pass records the reference and the second pass fills in the offset once the label's address is known.

## How it works

| Stage | What it does |
| --- | --- |
| Macro preprocessing | Reads `mcro` / `mcroend` definitions and expands invocations into an intermediate `.am` file. |
| First pass | Parses instructions and directives, tracks code and data addresses, builds the symbol table, and records references that need to be resolved later. |
| Second pass | Resolves symbol references, patches branch and jump instructions, and writes the object file and symbol listings. |

## Supported instructions and directives

The assembler accepts 27 machine instructions. Operands are comma-separated and registers use a `$` prefix.

| Format | Instructions | Operand order | Example |
| --- | --- | --- | --- |
| R | `add`, `sub`, `and`, `or`, `nor` | Source register, source register, destination register | `add $1,$2,$3` |
| R | `move`, `mvhi`, `mvlo` | Source register, destination register | `move $1,$2` |
| I | `addi`, `subi`, `andi`, `ori`, `nori` | Source register, signed immediate, destination register | `addi $1,-5,$2` |
| I | `beq`, `bne`, `blt`, `bgt` | Register, register, target label | `bne $1,$0,LOOP` |
| I | `lb`, `lh`, `lw`, `sb`, `sh`, `sw` | Base register, signed byte offset, destination register for loads or source register for stores | `lw $1,4,$2` |
| J | `jmp` | Target label or register | `jmp LOOP` or `jmp $31` |
| J | `la`, `call` | Target label | `la MESSAGE`, `call PRINT` |
| J | `hlt` | No operands | `hlt` |

| Directive | Purpose | Example |
| --- | --- | --- |
| `.db`, `.dh`, `.dw` | Store comma-separated signed integers as 1, 2, or 4 bytes per value, respectively. | `.dw 42,-7` |
| `.asciz` | Store a quoted string followed by a zero byte. | `.asciz "Hello"` |
| `.entry` | List a symbol defined in the file and its address in the `.ent` output. | `.entry START` |
| `.extern` | Declare a symbol defined elsewhere. References to it are listed in the `.ext` output. | `.extern PRINT` |

Use `mcro NAME` and `mcroend` to define a macro, then write `NAME` on its own line to expand it.

## Build and run

Use GCC, Make, and a POSIX shell on Linux or WSL. The Makefile builds with `-Wall -ansi -pedantic`.

```sh
make
./assembler tests/cases/valid/pipeline_example.as
```

The example expands a macro, resolves a forward branch and a data label, and records a call to an external symbol. Output files are written beside the input file.

| File | Contents |
| --- | --- |
| `.am` | Assembly source after macro expansion. |
| `.ob` | Code and data sizes, followed by addresses and hexadecimal bytes. |
| `.ent` | Entry symbols and their addresses, when present. |
| `.ext` | External symbol names and the addresses where they are referenced, when present. |

You can pass several `.as` files in one invocation. Invalid input produces diagnostics, with a file and line number where available, and a nonzero exit status.

## Tests and source layout

Run `make test` to build the program and check that valid fixtures are accepted and invalid fixtures are rejected. Generated files and diagnostic logs are written to `tests/output/`. Run `make clean` to remove the executable and build objects.

- `src/assembler/` coordinates the pipeline for each input file.
- `src/preprocessor/`, `src/first_pass/`, and `src/second_pass/` implement its stages.
- `src/common/` provides shared data structures, parsing helpers, and diagnostics.
- `include/` contains the corresponding headers.
- `tests/cases/` contains valid and invalid assembly fixtures.

## License

This project is available under the [MIT License](LICENSE).
