## Compiler

### Prerequisites

- A C compiler (GCC recommended)
- Command-line access (Terminal / Command Prompt)
- Input source file written in the supported mini language

### How to Run the code

```bash

$ gcc parser.c -o parser

```

This will generate an executable file named `parser`.

### Step 2: Create an Input File

Create a text file (for example, `input.txt`) and write a valid program using the supported syntax.

Example:

```bash
int x = 10;
int y = 20;
int z = x + y;
print(z);
```

---

### Step 3: Run the Program

Execute the program by passing the input file as a command-line argument:

```bash
./parser input.txt
```

---

### Expected Output

If the input file is syntactically and semantically correct, the program will execute and
display the output of the `print` statements.

Example output:

30

---

### Error Handling

If the input file contains:

- lexical errors,
- syntax errors, or
- semantic errors,

the program will terminate and display an appropriate error message along with the
line and column number where the error occurred.
