/* Usuarios locales: registro, inicio de sesion, contrasenas y menu de usuario. */
#ifndef USUARIOS_H
#define USUARIOS_H

#include <stddef.h>

/**
 * @brief Gestiona inicio de sesion/registro multiusuario local
 *
 * Debe ejecutarse antes de inicializar la base principal para definir
 * el perfil activo y enrutar el archivo de datos del usuario.
 *
 * @return 1 si se eligió un usuario válido, 0 si se cancela/sale
 */
int iniciar_sesion_multiusuario_local(void);

/**
 * @brief Muestra el nombre actual del usuario
 */
void mostrar_nombre_usuario(void);

/**
 * @brief Permite editar el nombre del usuario
 */
void editar_nombre_usuario(void);

/**
 * @brief Menú de gestión de usuario
 */
void menu_usuario(void);

/** Tamaño de buffer suficiente para cualquier hash guardado (nuevo o viejo). */
#define AUTH_HASH_SIZE 128

/** Escribe 32 hex aleatorios. Devuelve 0 (y deja la sal vacia) si no hay
 * generador aleatorio o @p out_size < 33: no hay sal de respaldo. */
[[nodiscard]] int auth_generate_salt_hex(char *salt_out, size_t out_size);

/**
 * @brief Calcula el hash a guardar: "pbkdf2-sha256$<iteraciones>$<64 hex>".
 * Deja @p hash_out vacío si @p out_size no alcanza (usar AUTH_HASH_SIZE).
 */
void auth_build_password_hash(const char *plain_password, const char *salt_hex,
                              char *hash_out, size_t out_size);

/**
 * @brief Verifica una contraseña contra el hash guardado, en formato PBKDF2 o en
 * el formato viejo (FNV-1a) de versiones anteriores.
 * @param rehash Si no es NULL, recibe 1 cuando la contraseña coincide pero el hash
 * es viejo o tiene menos iteraciones de las actuales: conviene regenerarlo.
 * @return 1 si coincide.
 */
[[nodiscard]] int auth_password_matches(const char *plain_password, const char *salt_hex,
                                        const char *stored_hash, int *rehash);

#ifdef UNIT_TEST
/* Activa @p username como lo hace el login; devuelve lo mismo que el login. */
int auth_test_activar_usuario(const char *username);
#endif

#endif
