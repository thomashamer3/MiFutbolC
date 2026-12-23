/*
 * Objetivos de fuzzing. Cada fuzz_*.c define LLVMFuzzerTestOneInput, asi sirve
 * igual para libFuzzer, para AFL++ y para fuzz_main.c, que repite el corpus con
 * cualquier compilador. Todo corre en el sandbox y la base vuelve a su estado
 * inicial despues de cada entrada que la modifica.
 */
#ifndef FUZZ_H
#define FUZZ_H

#include <stddef.h>
#include <stdint.h>

int LLVMFuzzerTestOneInput(const uint8_t *datos, size_t largo);
int LLVMFuzzerInitialize(int *argc, char ***argv);

/* Abre la base del objetivo con datos y deja mudas la entrada y la salida. */
void fuzz_preparar(const char *nombre);

/* Antes y despues de cada entrada: restaura la base, y aborta si
 * el codigo dejo algo mal (sentencias o archivos abiertos). */
void fuzz_antes(void);
void fuzz_despues(void);

/* Copia de @p datos terminada en cero, del tamano justo para que ASan vea
 * cualquier lectura de mas. */
char *fuzz_texto(const uint8_t *datos, size_t largo);

/* Escribe la entrada en "<importaciones>/<archivo>". */
void fuzz_archivo(const char *dir, const char *archivo, const uint8_t *datos, size_t largo);

#endif
