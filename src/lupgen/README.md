# Lookup table generators

These standalone programs generate lookup tables for XRIF's packing methods. Building XRIF does not require running the generators.

## bitshift_and_nibbles_lupgen.c

The current bytepack renibble encoder computes the sign and nibbles directly. To reproduce the original `bitshift_and_nibbles` table for comparison, run
```
$ gcc -o bitshift_and_nibbles_lupgen bitshift_and_nibbles_lupgen.c
$ ./bitshift_and_nibbles_lupgen > bitshift_and_nibbles.inc
```

## bit_to_position_lupgen.c

This program creates the lookup table `bit_to_position`, used in the `bitpack` reordering method.  To create the lookup table do
```
$ gcc -o bit_to_position_lupgen bit_to_position_lupgen.c
$ ./bit_to_position_lupgen > bit_to_position.inc
```

## set_bits_lupgen.c

This program creates the lookup table `set_bits`, used in the `bitpack` reordering method.  To create the lookup table do
```
$ gcc -o set_bits_lupgen set_bits_lupgen.c
$ ./set_bits_lupgen > set_bits.inc
```

