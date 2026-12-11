# Relationship notation

The notation is deliberately not standard Crow's Foot cardinality notation. It describes the physical FK's optionality and semantic kind, and whether a semantic relationship participates in the namespace hierarchy. It is monochrome; color is not required to interpret it.

## Primitive symbols

| Primitive | Meaning |
| --- | --- |
| Open three-pronged crow's foot | Reference |
| Outline triangle | Descriptive |
| Filled triangle | Ownership |
| Open circle | Optional (nullable FK) |
| Short transverse stroke | Ownership or Descriptive outside the immediate structural path |
| Open square at the child module boundary | Structural child in Module membership (no physical FK) |

Place the FK kind, optionality and outside-path symbols at the FK-containing entity. For Descriptive this is the described artifact. The base of either triangle lies against the entity boundary and its vertex points toward the connector. The crow's foot also widens toward the entity. Rotate the glyph according to the final segment on all four sides. Draw the optional circle next to the glyph on the connector side. Place the outside-path stroke before the optional circle or, for a mandatory FK, before the glyph. For Ownership and Descriptive, a triangle without a stroke carries structure. Reference always uses the crow's foot. Show role text only when specified.

## Complete combinations

The following ASCII schematic shows order only, not final artwork. Right side is the FK-containing entity. The triangle's vertical base is against that entity. Glyphs: open foot = < with central prong, descriptive = ◁, ownership = ◀, optional = ○, outside path = |, structural child = □.

| Kind | Path | Mandatory | Optional |
| --- | --- | --- | --- |
| Reference | n/a | line + foot | line + circle + foot |
| Descriptive | within | line + outline triangle | line + circle + outline triangle |
| Descriptive | outside | line + stroke + outline triangle | line + stroke + circle + outline triangle |
| Ownership | within | line + filled triangle | line + circle + filled triangle |
| Ownership | outside | line + stroke + filled triangle | line + stroke + circle + filled triangle |

There are ten physical relationship variants plus the module membership edge, marked by an open square.

![Relationship symbols](relationship-notation.svg)

## Hierarchy and orientation

Structural Descriptive points from the artifact to its dictionary or enum child. Its FK is placed on the artifact, and the outline triangle stays at that FK endpoint in both variants. An ordinary FK to an external dictionary or enum is Reference unless explicitly marked as Descriptive outside path. The filled triangle without a stroke identifies structural Ownership. Module membership alone uses an open square at the direct child module boundary. One side touches the entity and the connector joins the opposite side at its midpoint. Rotate the square with the final segment on all four sides. Membership derives from immediate namespace parentage and carries no FK or SQL. A namespace-only module may be used as a graphical referenced endpoint. Its actual FK target resolves to the nearest non-namespace-only ancestor, as specified in methodology.md.

Use the same orthogonal router, line color and rounded corners for physical MDM relationships and module membership. Automatic routes prefer a straight line, then fewer bends, then a shorter path that avoids tables. Persist user-adjusted routes. Glyph order and orientation are invariant under rotation. No labels are needed for kind, optionality or path status.
