// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 Kevin S. Zanzi

#ifndef BASE_ELEMENTS_H
#define BASE_ELEMENTS_H

#include "base_comp_base.h"
#include "base_registry.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Concrete built-in elements inheriting from the abstract CompBase contract.
 * Every built-in embeds `CompBase base;` as its first struct member so pointers
 * can be safely cast to `CompBase *` across the engine.
 */

/* Container element: `bloque` */
typedef struct {
  CompBase base;
} BaseElemBloque;

/* Text / heading element: `p`, `t1`, `t2`, `t3`, `t4` */
typedef struct {
  CompBase base;
} BaseElemText;

/* Trigger element: `botón` */
typedef struct {
  CompBase base;
} BaseElemBoton;

/* Link element: `enlace` */
typedef struct {
  CompBase base;
} BaseElemEnlace;

/* Image element: `img` */
typedef struct {
  CompBase base;
} BaseElemImg;

typedef struct {
  CompBase base;
} BaseElemTramo;
typedef struct {
  CompBase base;
} BaseElemLista;
typedef struct {
  CompBase base;
} BaseElemItem;

/* Registers all built-in elements (bloque, p, t1..t4, botón, enlace, img). */
int base_elements_register_all(BaseRegistry* reg);

/*
 * Creates a CompBase instance for a user-defined `comp Name(params):`
 * declaration using the standard component vtable (no strcmp dispatch needed).
 */
CompBase* base_component_create(const BaseCompDef* def);

#ifdef __cplusplus
}
#endif

#endif /* BASE_ELEMENTS_H */
