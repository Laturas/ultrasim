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

#define BYTES (133554432 * sizeof(u64))

#define BITFIELD_GET(bits, n) (bits[n >> 6] >> (n & 63)) & 1

enum Direction {
    RIGHT = 0,
    LEFT = 1,
};

// write 1: |= 1 << n 
// write 0: &= ~(1 << n)

// Step 1: &= ~(1 << n) (unconditionally set it to 0)
// Step 2: |= bit << n  (unconditionally write the bit)

#define WRITE_SHIFT 0
#define NEXT_DIR_SHIFT 1
#define NEXT_STATE_SHIFT 2

#define INSTRUCTION(state, read_bit) (5 * ((2 * state) + read_bit))

#define BITFIELD_SET(bits, n, set_to) (bits[n >> 6] ^= ((set_to) ^ bits[n >> 6]) & (1ULL << (n & 63)))
#define GET_WRITE_INSTRUCTION(machine, state, read_bit) ((machine >> (INSTRUCTION(state, read_bit) + WRITE_SHIFT)) & 1)
#define GET_DIRECTION(machine, state, read_bit) ((i64)1 - (i64)(((machine >> (INSTRUCTION(state, read_bit) + NEXT_DIR_SHIFT)) & 1) * 2))
#define GET_NEXT_STATE(machine, state, read_bit) ((machine >> (INSTRUCTION(state, read_bit) + NEXT_STATE_SHIFT)) & 0x7ULL)
                                                
#define HALT_STATE 0x7
/**
* Returns 0 if the machine did not halt. Otherwise, returns the number of steps it halted in.
*/
u64 ultrasim_exec(const packed_machine machine, const u64 max_steps) {
    i64 position = BYTES / 2;
    u64* tape = calloc(BYTES, sizeof(u64));
    u64 current_state = 0;

    for (u64 i = 0; i < max_steps; ++i) {
        u64 read = BITFIELD_GET(tape, position);
        tape[position >> 6] &= ~(1ULL << (position & 63));
        tape[position >> 6] |= (u64)(GET_WRITE_INSTRUCTION(machine, current_state, read)) << (position & 63);
        position += (i64)GET_DIRECTION(machine, current_state, read);
        if (current_state == HALT_STATE) return i;
        current_state = GET_NEXT_STATE(machine, current_state, read);
    }
    return 0;
}

/// Parses a TM code from input_string and writes it into the provided machine field.
/// Assumes a valid code. Assumes valid memory address to write to.
/// TM codes are given in the following format: (1 or 0 indicating what to write)(L or R denoting the direction to move)(A-F indicating the next state to move to)
packed_machine parse_machine(const String input_string) {
    packed_machine to_output = 0;

    for (u64 i = 0; i < 6; i++) {
        u64 write_1 = (input_string.str[(7*i) + 0] - '0') & 1;
        u64 write_2 = (input_string.str[(7*i) + 3] - '0') & 1;

        u64 dir_1 = (input_string.str[(7*i) + 1] == 'R') ? RIGHT : LEFT;
        u64 dir_2 = (input_string.str[(7*i) + 4] == 'R') ? RIGHT : LEFT;

        u64 next_state_1 = (input_string.str[(7*i) + 2] <= 'F' && input_string.str[(7*i) + 2] >= 'A')
            ? input_string.str[(7*i) + 2] - 'A'
            : HALT_STATE;
        u64 next_state_2 = (input_string.str[(7*i) + 5] <= 'F' && input_string.str[(7*i) + 5] >= 'A')
            ? input_string.str[(7*i) + 5] - 'A'
            : HALT_STATE;
        to_output |= write_1 << (i*10 + 0);
        to_output |= dir_1 << (i*10 + 1);
        to_output |= next_state_1 << (i*10 + 2);

        to_output |= write_2 << (i*10 + 5);
        to_output |= dir_2 << (i*10 + 6);
        to_output |= next_state_2 << (i*10 + 7);
    }
    // fprintf(stderr, "%llx\n", to_output);
    return to_output;
}

// Linux specific behavior. You can get rid of this as long as you remove the timing information.
// There's something equivalent on Windows
#include <sys/time.h>

u64 ascii_to_u64(const char *s) {
    u64 v = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    return v;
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

    u64 steps = ascii_to_u64(argv[2]);

    struct timeval start, end;
        
    gettimeofday(&start, NULL);
    i64 result = ultrasim_exec(to_simulate, steps);
    gettimeofday(&end, NULL);
    if (result == 0) {
        fprintf(stderr, "Machine did not halt in %llu steps", steps);
        fprintf(stderr, "\nComputed in %lf seconds\n", ((end.tv_sec - start.tv_sec) * 1000000 + end.tv_usec - start.tv_usec) / 1000000.0);
        return 0;
    }
    fprintf(stderr, "\nComputed in %lf seconds\n", ((end.tv_sec - start.tv_sec) * 1000000 + end.tv_usec - start.tv_usec) / 1000000.0);
    fprintf(stderr, "Machine halted in %llu steps\n", result);
    return 0;
}