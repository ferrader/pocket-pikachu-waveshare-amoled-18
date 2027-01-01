#!/usr/bin/env python3
"""Génère src/anims_remaster.h / src/anims_remaster.cpp (thème « Remaster »).

Le thème Remaster est le thème Original (mêmes animations, mêmes images, mêmes durées,
même logique) dont les images sont remplacées, quand elle existe, par la version
colorisée de anims_originals_color/AOC_<NOM>/ (images 36 x 30, PPM couleur natif).

Correspondance : AOC_<NOM>/AOC_<NOM>_frame_NN.ppm <-> NN-ième image de A_<NOM> dans
src/anims.h (identifiant F_* relu dans AOC_<NOM>_info.txt et vérifié contre anims.h).
Les animations de anims.h sans dossier AOC_<NOM> gardent leurs images d'origine ; elles
sont listées à la fin de l'exécution et dans le fichier généré.

Sortie :
  - RMST_PALETTE[]         : couleurs RGB565 ; 0 = blanc (pixel éteint, transparent),
                             1 = noir (pixel allumé, couleur « allumé » du thème)
  - RMST_FRAMES[n][1080]   : 1 octet (indice de palette) par pixel, ligne par ligne
  - RMST_OF_FRAME[622]     : image Remaster de chaque FrameId de anims.h (RMST_NONE = aucune)

Usage : python3 tools/gen_anims_remaster.py <racine du projet>
"""
import os
import re
import sys

W, H = 36, 30


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    parts = data.split(maxsplit=4)
    if parts[0] != b"P6" or int(parts[3]) != 255:
        raise ValueError(f"{path}: PPM P6 8 bits attendu")
    w, h = int(parts[1]), int(parts[2])
    px = parts[4]
    if (w, h) != (W, H) or len(px) < w * h * 3:
        raise ValueError(f"{path}: taille {w}x{h} (attendu {W}x{H})")
    return [tuple(px[i * 3:i * 3 + 3]) for i in range(w * h)]


def rgb565(c):
    r, g, b = c
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def parse_anims_h(path):
    txt = open(path, encoding="utf-8").read()
    frame_ids = dict(re.findall(r"^\s*(F_\w+) = (\d+),", txt, re.M))
    anim_ids = re.findall(r"^\s*(A_\w+) = (\d+),", txt, re.M)
    idx = {int(i): [int(x) for x in v.split(",")]
           for i, v in re.findall(r"static const uint16_t ANIM_IDX_(\d+)\[\] = \{([0-9,]+)\};", txt)}
    frame_count = int(re.search(r"#define ANIM_FRAME_COUNT (\d+)", txt).group(1))
    anims = [(name, int(i), idx[int(i)]) for name, i in anim_ids]
    return {k: int(v) for k, v in frame_ids.items()}, anims, frame_count


def main(root):
    src = os.path.join(root, "src")
    color_dir = os.path.join(root, "anims_originals_color")
    frame_ids, anims, frame_count = parse_anims_h(os.path.join(src, "anims.h"))

    palette = [(255, 255, 255), (0, 0, 0)]
    frames = []          # (commentaire, [indices])
    of_frame = {}        # FrameId -> indice dans frames
    used, missing = [], []
    for name, aid, fidx in anims:
        nom = name[2:]
        d = os.path.join(color_dir, "AOC_" + nom)
        if not os.path.isdir(d):
            missing.append((name, len(fidx)))
            continue
        ppms = sorted(f for f in os.listdir(d) if re.fullmatch(rf"AOC_{nom}_frame_\d+\.ppm", f))
        if len(ppms) != len(fidx):
            raise ValueError(f"{d}: {len(ppms)} images, {len(fidx)} dans {name}")
        info = open(os.path.join(d, f"AOC_{nom}_info.txt"), encoding="utf-8").read()
        ids = re.findall(r"id=(F_\w+) \(#(\d+)\)", info)
        if [int(n) for _, n in ids] != fidx or any(frame_ids[f] != int(n) for f, n in ids):
            raise ValueError(f"{d}: identifiants d'images différents de {name}")
        for k, f in enumerate(ppms):
            pix = read_ppm(os.path.join(d, f))
            out = []
            for c in pix:
                if c not in palette:
                    palette.append(c)
                out.append(palette.index(c))
            of_frame[fidx[k]] = len(frames)
            frames.append((f"{ids[k][0]} <- {f[:-4]}", out))
        used.append((name, len(fidx)))
    if len(palette) > 255:
        raise ValueError("trop de couleurs")
    known = {"AOC_" + n[2:] for n, _ in used}
    extra = sorted(x for x in os.listdir(color_dir) if x.startswith("AOC_") and x not in known)
    if extra:
        raise ValueError(f"dossiers AOC_ sans animation A_ correspondante : {extra}")

    hdr = []
    w = hdr.append
    w("// Fichier généré par tools/gen_anims_remaster.py - NE PAS MODIFIER À LA MAIN")
    w("// Thème « Remaster » : images colorisées de anims_originals_color/ (AOC_<NOM>) qui")
    w("// remplacent, à l'affichage, les images des animations A_<NOM> de anims.h (même taille")
    w("// 36 x 30, mêmes FrameId, mêmes durées). Une image sans version AOC reste monochrome.")
    w("#pragma once")
    w("#include <stdint.h>")
    w('#include "anims.h"')
    w("")
    w(f"#define RMST_PALETTE_SIZE {len(palette)}")
    w(f"#define RMST_FRAME_COUNT {len(frames)}")
    w(f"#define RMST_FRAME_BYTES {W * H}   // 1 octet (indice de palette) par pixel")
    w("#define RMST_NONE 0xFFFF")
    w("#define RMST_COL_WHITE 0   // pixel éteint (transparent quand l'image est superposée)")
    w("#define RMST_COL_BLACK 1   // pixel allumé : couleur « allumé » du thème (COL_PIX_ON)")
    w("")
    w("// Animations reprises de l'Original (aucun dossier AOC_<NOM>) :")
    for name, n in missing:
        w(f"//   {name} ({n} image{'s' if n > 1 else ''})")
    w("")
    w("extern const uint16_t RMST_PALETTE[RMST_PALETTE_SIZE];")
    w(f"extern const uint8_t RMST_FRAMES[RMST_FRAME_COUNT][RMST_FRAME_BYTES];")
    w("extern const uint16_t RMST_OF_FRAME[ANIM_FRAME_COUNT];")
    w("")
    w("// Image Remaster de l'image frameId de anims.h, nullptr s'il n'y en a pas.")
    w("static inline const uint8_t* remasterFrame(uint16_t frameId) {")
    w("  if (frameId >= ANIM_FRAME_COUNT || RMST_OF_FRAME[frameId] == RMST_NONE) return nullptr;")
    w("  return RMST_FRAMES[RMST_OF_FRAME[frameId]];")
    w("}")
    w("")

    cpp = []
    w = cpp.append
    w("// Fichier généré par tools/gen_anims_remaster.py - NE PAS MODIFIER À LA MAIN")
    w("// Définit les données de anims_remaster.h (une seule fois dans le programme)")
    w('#include "anims_remaster.h"')
    w("")
    w("// Palette RGB565 (même codage que COL_BG / COL_PIX_ON de config.h). const => flash.")
    w("const uint16_t RMST_PALETTE[RMST_PALETTE_SIZE] = {")
    for i, c in enumerate(palette):
        w(f"  0x{rgb565(c):04X},  // {i} : RGB{c}")
    w("};")
    w("")
    w("// Images : pixel n (= y * 36 + x) -> octet n. const => flash.")
    w("const uint8_t RMST_FRAMES[RMST_FRAME_COUNT][RMST_FRAME_BYTES] = {")
    for com, px in frames:
        w(f"  /* {com} */ {{{','.join(map(str, px))}}},")
    w("};")
    w("")
    w("const uint16_t RMST_OF_FRAME[ANIM_FRAME_COUNT] = {")
    vals = [str(of_frame[i]) if i in of_frame else "RMST_NONE" for i in range(frame_count)]
    for i in range(0, frame_count, 12):
        w("  " + ", ".join(vals[i:i + 12]) + ",")
    w("};")
    w("")

    with open(os.path.join(src, "anims_remaster.h"), "w", encoding="utf-8") as f:
        f.write("\n".join(hdr))
    with open(os.path.join(src, "anims_remaster.cpp"), "w", encoding="utf-8") as f:
        f.write("\n".join(cpp))
    print(f"{len(used)} animations colorisées, {len(frames)} images, {len(palette)} couleurs, "
          f"{len(frames) * W * H} octets")
    print(f"{len(missing)} animations reprises de l'Original :")
    for name, n in missing:
        print(f"  {name} ({n})")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
