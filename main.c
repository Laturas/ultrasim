#include <stdio.h>
#include <stdlib.h>
#include "asserts.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef char i8;
typedef short i16;
typedef int i32;
typedef long long i64;
typedef size_t usize;

#define true 1
#define false 0
#define bool char

typedef struct {
    char* str;
    usize length;
} String;

// 5 bits per instruction
// 2 instructions per state. 6 states * 2 = 12. 12 * 5 = 60
// This needs to be < 64 bits to fit in a single register.
typedef u64 packed_machine;
// How to execute:
// state is accessed at 
// (2 * next instruction) + read_bit;
// 

#define BYTES (33554432 * sizeof(u64))

#define BITFIELD_GET(bits, n) (bits[n >> 6] >> (n & 63)) & 1

// write 1: |= 1 << n 
// write 0: &= ~(1 << n)

// Step 1: &= ~(1 << n) (unconditionally set it to 0)
// Step 2: |= bit << n  (unconditionally write the bit)

// Alternatively: x ^= (-bit_value ^ x) & (1 << n)
#define BITFIELD_SET(bits, n, set_to) bits[n >> 6] ^= (set_to ^ bits[n >> 6]) & ((typeof(*bits))1 << (n & 63))
#define GET_WRITE_INSTRUCTION(machine, state, read_bit) ((machine & (1 << ((state << 1)<< read_bit))) >> ((state << 1)+ read_bit))
#define GET_DIRECTION(machine, state, read_bit) (-((machine & (1 << (((state << 1)+ read_bit) + 1))) >> (((state << 1)+ read_bit) + 1)))
#define GET_NEXT_STATE(machine, state, read_bit) ((machine & (0x7 << (((state << 1)+ read_bit) + 2))) >> (((state << 1)+ read_bit) + 2))
#define HALT_STATE 0x7
/**
* Returns 0 if the machine did not halt. Otherwise, returns the number of steps it halted in.
*/
i64 ultrasim_exec(const packed_machine machine, const i64 max_steps) {
    i64 position = BYTES / 2;
    u64* tape = calloc(33554432, sizeof(u64));
    u64 current_state = 0;

    for (i64 i = 0; i < max_steps; ++i) {
        u64 read = BITFIELD_GET(tape, position);
        BITFIELD_SET(tape, position, GET_WRITE_INSTRUCTION(machine, current_state, read)); // 111 (next state) 1 (direction) 1 (write)
        position += GET_DIRECTION(machine, current_state, read);
        current_state = GET_NEXT_STATE(machine, current_state, read);
        if (current_state == HALT_STATE) return i;
    }
    return 0;
}

// packed_machine parse_machine(const char* const input_machine) {
//     packed_machine output_machine = 0;
//     for (int i = 0; i < 12; i++) {
//         // 0123456
//         state = input_machine[i * 7]
//     }
//     return output_machine;
// }

#define LETTER_TO_INDEX(a) (((a) & 31) - 1)
#define NUMBER_TO_INT(a) ((a) & 15)
#define IS_VALID_TM_CODE_CHAR(a) (('0' <= (a) && (a) <= '9') /*|| ('a' <= (a) && (a) <= 'z')*/ || ('A' <= (a) && (a) <= 'Z') || ((a) == '_' || (a) == '-'))
#define IS_WHITESPACE(a) ((a == ' ') || (a == '\n') || (a == '\t'))
#define END_CHAR_OF_STR(_string) (_string.str[_string.length])
#define IS_NUMERIC(a) ('0' <= (a) && (a) <= '9')
#define NUMERIC_TO_INT(a) ((a) - '0')
#define INT_TO_NUMERIC(a) ((a) + '0')
#define IS_DIRECTION(a) ((a) == 'R' || (a) == 'L')
#define CHAR_TO_DIR(a) ((a) == 'R' ? 0 : 1)
#define IS_CAPITAL_ASCII_CHAR(a) ('A' <= (a) && (a) <= 'Z')
#define STATE_TO_CHAR(a) ((a) + 'A')
#define STATE_TO_INT(a) ((a) + '0')

/// Parses a TM code from input_string and writes it into the provided machine field.
/// Assumes a valid code. Assumes valid memory address to write to.
/// TM codes are given in the following format: (1 or 0 indicating what to write)(L or R denoting the direction to move)(A-F indicating the next state to move to)
packed_machine parse_machine(const String input_string) {
    packed_machine to_output = 0;
    enum Expectation {
        WRITE,
        MOVE,
        NEXT_STATE, 
        END_ROW, // Denotes a break with '_'
        // Sounds not implemented yet.
    };

    enum Expectation current_expectation = WRITE;
    usize current_state = 0;
    usize current_symbol = 0;

    for (int i = 0; i < input_string.length; i++) {
        if (current_state >= 6) return 0;

        char char_to_process = input_string.str[i];
        switch (current_expectation) {
            case WRITE: {
                if (IS_NUMERIC(char_to_process)) {
                    // OUT_machine[current_state][current_symbol].write = NUMERIC_TO_INT(char_to_process);
                    to_output |= NUMERIC_TO_INT(char_to_process) << ((current_state << 1) + current_symbol);

                    current_expectation = MOVE;
                } else {
                    if (char_to_process != '-') return 0;
                    to_output |= 1 << (current_state + current_symbol);
                    current_expectation = MOVE;
                }
            } break;
            case MOVE: {
                if (IS_DIRECTION(char_to_process)) {
                    to_output |= CHAR_TO_DIR(char_to_process) << ((current_state << 1) + current_symbol + 1);
                    current_expectation = NEXT_STATE;
                } else {
                    if (char_to_process != '-') return 0;
                    to_output |= 0 << ((current_state << 1) + current_symbol + 1);
                    current_expectation = NEXT_STATE;
                }
            } break;
            case NEXT_STATE: {
                // Invalid next states are interpreted as "HALT". This means you could denote it with 'H', '-', or 'Z'
                if (IS_CAPITAL_ASCII_CHAR(char_to_process) && (char_to_process) <= ('A' + 6) && (char_to_process) >= 'A') {
                    u64 next_state = char_to_process - 'A';
                    to_output |= next_state << ((current_state << 1) + current_symbol + 2);
                } else {
                    to_output |= HALT_STATE << ((current_state << 1) + current_symbol + 2);
                }
                if (current_symbol + 1 < 2) {
                    current_expectation = WRITE;
                    current_symbol++;
                } else {
                    current_expectation = END_ROW;
                }
            } break;
            case END_ROW: {
                if (char_to_process == '_') {
                    current_expectation = WRITE;
                    current_state++;
                    current_symbol = 0;
                }
            } break;

            default: assert("Unreachable", false);
        }
    }
    if (current_state != 6 || current_symbol != 2 - 1) {
        return 0;
    }
    if (current_expectation == END_ROW) {
        return to_output;
    } else {
        return 0;
    }
}

int main(int argc, char* argv[]) {
    // <exe> <machine> <steps>
    if (argc != 3) {
        fprintf(stderr, "Invalid arguments\nUsage: <exe> <machine> <steps>\n");
        return -1;
    }
    int length = 0;
    while (argv[1][length] != '\0') length++;
    String tm_code = {.length = length, .str = argv[1]};
    packed_machine to_simulate = parse_machine(tm_code);

    if (to_simulate == 0) {
        fprintf(stderr, "Invalid TM code\n");
        return -1;
    }

    return 0;
}