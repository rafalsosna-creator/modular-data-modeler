# Relationship notation

The notation is deliberately not standard Crow's Foot cardinality notation. It describes the physical FK's optionality and semantic kind, and whether a semantic relationship participates in the namespace hierarchy. It is monochrome; color is not required to interpret it.

## Primitive symbols

| Primitive | Meaning |
| --- | --- |
| Open three-pronged crow's foot | Reference |
| Outline triangle | Descriptive |
| Filled triangle | Ownership |
| Open circle | Optional (nullable FK) |
| Short transverse stroke | Outside the immediate structural path; only Ownership |
| Open square at the child module boundary | Structural child in Module membership (no physical FK) |

The FK kind, optionality and outside-path symbols are placed at the FK-containing graphical entity. For descriptive relationships this is the described artifact, not the dictionary. The base of either triangle lies against the entity boundary; the vertex points outward toward the connector. The crow's foot similarly widens toward the entity. Rotate the glyph according to the final segment's direction, on all four sides. The optional circle is directly adjacent to the glyph on the connector side. The outside-path stroke is further away, before the optional circle or the glyph if mandatory. No circle means mandatory; no stroke means within the immediate path for Ownership. Reference and Descriptive never have the stroke; Descriptive is always structural. Role text is independent of these symbols and omitted when empty.

## Complete combinations

The following ASCII schematic shows order only, not final artwork. Right side is the FK-containing entity. The triangle's vertical base is against that entity. Glyphs: open foot = < with central prong, descriptive = ◁, ownership = ◀, optional = ○, outside path = |, structural child = □.

| Kind | Path | Mandatory | Optional |
| --- | --- | --- | --- |
| Reference | n/a | line + foot | line + circle + foot |
| Descriptive | always within | line + outline triangle | line + circle + outline triangle |
| Ownership | within | line + filled triangle | line + circle + filled triangle |
| Ownership | outside | line + stroke + filled triangle | line + stroke + circle + filled triangle |

There are eight physical relationship variants plus the module membership edge, marked by an open square.

![Relationship symbols](relationship-notation.svg)

## Hierarchy and orientation

Structural parent/child direction is not the same as the physical FK direction in descriptive relationships. Do not reverse a glyph simply to indicate structural direction. Descriptive always establishes immediate namespace parentage. The outline triangle at the described artifact identifies the structural child at the opposite end; no square or outside-path stroke is rendered, regardless of optionality. A non-ownership relationship to an external dictionary/enum is Reference. Ownership never has a square: its filled triangle without the outside-path stroke already identifies the structural child. An open square identifies the structural child only for Module membership. No redundant marker is needed. Membership is derived from immediate namespace parentage. Draw an open square at the direct child module boundary, with one side touching the entity and the connector joining the opposite side at its midpoint. The square has an empty interior and equal sides. Rotate its placement with the final segment on all four sides. Membership has no optional circle, outside-path stroke, or physical FK glyph; it generates no FK or SQL. A namespace-only module may be used as a graphical referenced endpoint; the actual FK target resolves to the nearest non-namespace-only ancestor, as specified in methodology.md.

Use orthogonal connectors and persist user-adjusted routes. Glyph order and orientation are invariant under rotation; exact sizes, line weights and spacing may be tuned during implementation. No labels are needed for kind, optionality or path status.
