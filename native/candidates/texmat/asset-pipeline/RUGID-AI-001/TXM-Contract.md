# GY-TXM/0: experimental raster material companion

This is an opt-in authoring/runtime boundary experiment for RUGID-AI-001 P1. It is
not GY-GVA/0, does not change vector files, and is not a release or GPU upload
contract. No changes to the existing container binary layout are required.
Enable the experimental-txm Cargo feature on goya-graphics-container; the
default format enum and accepted magic values are unchanged.

| Field | Contract |
| --- | --- |
| Magic/extension | TXM followed by NUL, .txm |
| Envelope | Existing Gavi graphics container, Baseline envelope profile tag, feature bits 0 |
| Sections | Exactly TXHD, ALBD, NRML, ORMP. All mandatory, stored, version 0; TXHD alignment 8 bytes, planes 16 bytes. |
| TXHD | 12 bytes: base width u32 LE, base height u32 LE, mip count u16 LE, reserved u16 LE zero |
| ALBD | RGBA8; RGB uses sRGB transfer, alpha is straight linear coverage |
| NRML | RGB8 tangent-space XYZ, mapped as signed UNORM (0 represents −1; 255 represents +1) |
| ORMP | RGB8 linear occlusion, roughness, metallic, in that order |
| Limits | 1–2048 pixels per side, 1–12 mips, 24 MiB per section, 64 MiB total |

Caller-supplied mips are in largest-to-smallest order; each axis floors division
by two independently with a minimum of one. A chain may stop early. Data after
1×1 is not allowed. Row pixels are top-to-bottom, left-to-right, interleaved
within each plane; each row is padded with zeros to 16 bytes. The caller passes
tight rows. The writer derives offsets from dimensions rather than storing
untrusted per-mip offsets. The reader verifies section digests, sizes, padding
and the complete bounded chain before borrowing slices. It does not copy pixel
data into an intermediate image.

Example:

    use goya_graphics_container::texture::{encode, MipInput, Texture};
    let bytes = encode(1, 1, &[MipInput {
        albedo_srgb_rgba8: &[194, 108, 51, 255],
        normal_xyz_rgb8: &[128, 128, 255],
        orm_linear_rgb8: &[255, 104, 0],
    }])?;
    let material = Texture::open(&bytes)?;
    assert_eq!(material.levels()[0].albedo_srgb_rgba8.row_stride, 16);

The envelope profile is not used to infer colour space; each mandatory plane
has fixed physical semantics above. Changes to those semantics need a new
contract version. The .txm format does not claim all consumer targets support
the storage stride or byte layout. It is intentionally an uncompressed
interchange/authoring candidate.

Still open: independently verified mip filtering in linear light, normal
renormalisation and interpretation of material channels; texture format
conversion and alignment for target GPU APIs; renderer integration, streaming,
compressed hardware payloads, performance and equivalent-quality GVI variant
qualification. Supplied bytes are treated as authored values, not certified
unit normals or physically reasonable mip chains.

## Host reference mip builder

The same opt-in feature now exposes a separate host-side next-mip operation.
It uses area filtering including fractional borders for odd dimensions,
sRGB-to-linear premultiplied colour filtering with straight coverage on output,
linear scalar ORM filtering, and post-filter tangent-normal renormalisation.
A degenerate average normal falls back to +Z. Tests include the expected
linear-light value 156 for a black/black/white odd row, transparent colour
bleed, half-pixel bin weighting, and deterministic repeated encoding on the
pinned build. Cross-platform bit reproducibility and target upload formats
remain unqualified.

To build the owned doorway material with all mips, without changing GVA:

    cargo run --locked -p goya-graphics-container --features experimental-txm --example txm_doorway -- Doorway.txm

The fixture exercises the codec, not the physical RUGID renderer. It is not
bound to the doorway RGD or uploaded to GPU. The texture API still accepts
independently supplied mips; this optional host builder is not a runtime dependency.
