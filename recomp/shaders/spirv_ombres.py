"""macOS : tableaux de textures des lectures avec comparaison (T2DS, T2DARRAYS…, voir glsl.OMBRES_A_PART) marqués
« profondeur » dans le SPIR-V.

glslang donne le même OpTypeImage (Depth = 0) à « texture2D T2D[] » et à « texture2D T2DS[] ». SPIRV-Cross (MoltenVK)
déclare alors T2DS en texture2d, et Metal refuse sample_compare sur ce type : la compilation des matériaux qui lisent
une ombre échoue. Ici, chaque tableau T…S reçoit son propre type d'image, copie de l'original avec Depth = 1, et les
types des valeurs qui en dérivent (accès au tableau, chargement, image échantillonnée, OpImage) suivent : SPIRV-Cross
le déclare depth2d. Rien d'autre ne change.

  python spirv_ombres.py <fichier.spv> [...]      (modifie en place ; écrit le nombre de tableaux marqués)
"""
import re
import struct
import sys

OP_NAME, OP_TYPE_IMAGE, OP_TYPE_SAMPLED_IMAGE, OP_TYPE_RUNTIME_ARRAY, OP_TYPE_ARRAY, OP_TYPE_POINTER = 5, 25, 27, 29, 28, 32
OP_VARIABLE, OP_LOAD, OP_ACCESS_CHAIN, OP_IN_BOUNDS_ACCESS_CHAIN, OP_COPY_OBJECT = 59, 61, 65, 66, 83
OP_SAMPLED_IMAGE, OP_IMAGE, OP_FUNCTION = 86, 100, 54
UNIFORM_CONSTANT = 0
NOM_OMBRE = re.compile(r"^T(1D|2D|3D|CUBE|1DARRAY|2DARRAY|CUBEARRAY)S$")


def lire(mots):
    """Instructions : liste de listes de mots (en-tête de 5 mots à part)."""
    ins, i = [], 5
    while i < len(mots):
        n = mots[i] >> 16
        if n == 0:
            raise ValueError("SPIR-V invalid (instruction of 0 words)")
        ins.append(list(mots[i:i + n]))
        i += n
    return ins


def op(x):
    return x[0] & 0xffff


def faire(op_code, operandes):
    return [((len(operandes) + 1) << 16) | op_code] + list(operandes)


def nom_de(x):
    b = struct.pack(f"<{len(x) - 2}I", *x[2:])
    return b.split(b"\0", 1)[0].decode("utf-8", "replace")


def marquer(donnees):
    """Rend (nouveaux octets, nombre de tableaux marqués) ; les octets inchangés si rien à faire."""
    mots = list(struct.unpack(f"<{len(donnees) // 4}I", donnees))
    if mots[0] != 0x07230203:
        raise ValueError("not SPIR-V")
    ins = lire(mots)
    noms = {x[1]: nom_de(x) for x in ins if op(x) == OP_NAME}
    defs = {}
    for x in ins:
        if op(x) in (OP_TYPE_IMAGE, OP_TYPE_SAMPLED_IMAGE, OP_TYPE_RUNTIME_ARRAY, OP_TYPE_ARRAY, OP_TYPE_POINTER):
            defs[x[1]] = x
    cibles = [x for x in ins if op(x) == OP_VARIABLE and NOM_OMBRE.match(noms.get(x[2], ""))]
    if not cibles:
        return donnees, 0
    borne = mots[3]

    def neuf():
        nonlocal borne
        borne += 1
        return borne - 1

    remplace = {}        # ancien type → nouveau type, pour les valeurs dérivées des tableaux marqués
    retypes = set()      # valeurs (ids) dont le type a changé
    ajouts = {}          # id de la variable → instructions de types à insérer avant elle
    profondeur = {}      # image d'origine → (image Depth = 1, pointeur sur elle, image échantillonnée)
    for v in cibles:
        p = defs.get(v[1])
        if not p or op(p) != OP_TYPE_POINTER:
            continue
        ra = defs.get(p[3])
        if not ra or op(ra) not in (OP_TYPE_RUNTIME_ARRAY, OP_TYPE_ARRAY):
            continue
        im = defs.get(ra[2])
        if not im or op(im) != OP_TYPE_IMAGE:
            continue
        nouveaux = []

        def type_existant(code, operandes):
            """id d'un type déjà déclaré (ou ajouté ici) avec ces opérandes : SPIR-V interdit les doublons."""
            for x in ins + [y for l in ajouts.values() for y in l] + nouveaux:
                if op(x) == code and x[2:] == list(operandes):
                    return x[1]
            return None

        def type_(code, operandes):
            t = type_existant(code, operandes)
            if t is None:
                t = neuf()
                nouveaux.append(faire(code, [t] + list(operandes)))
            return t

        if im[1] not in profondeur:
            operandes = list(im[2:])
            operandes[2] = 1   # Depth
            i2 = type_(OP_TYPE_IMAGE, operandes)
            pi2 = type_(OP_TYPE_POINTER, [UNIFORM_CONSTANT, i2])
            si2 = type_(OP_TYPE_SAMPLED_IMAGE, [i2])
            profondeur[im[1]] = (i2, pi2, si2)
        i2, pi2, si2 = profondeur[im[1]]
        ra2 = type_(op(ra), [i2] + list(ra[3:]))
        p2 = type_(OP_TYPE_POINTER, [p[2], ra2])
        ajouts[v[2]] = nouveaux
        v[1] = p2
        retypes.add(v[2])
        remplace[im[1]] = i2
        for x in ins:   # pointeur sur l'élément et image échantillonnée d'origine
            if op(x) == OP_TYPE_POINTER and x[2] == UNIFORM_CONSTANT and x[3] == im[1]:
                remplace[x[1]] = pi2
            elif op(x) == OP_TYPE_SAMPLED_IMAGE and x[2] == im[1]:
                remplace[x[1]] = si2
    if not ajouts:
        return donnees, 0
    # types des valeurs dérivées, jusqu'au point fixe (ordre des blocs quelconque)
    change = True
    while change:
        change = False
        for x in ins:
            o = op(x)
            if o in (OP_ACCESS_CHAIN, OP_IN_BOUNDS_ACCESS_CHAIN, OP_LOAD, OP_COPY_OBJECT, OP_IMAGE):
                source = x[3]
            elif o == OP_SAMPLED_IMAGE:
                source = x[3]   # opérande image
            else:
                continue
            if source in retypes and x[2] not in retypes and x[1] in remplace:
                x[1] = remplace[x[1]]
                retypes.add(x[2])
                change = True
    # nouveaux types et variables retypées à la fin des déclarations globales (avant la première fonction) : les types
    # réutilisés peuvent être déclarés après la variable d'origine
    sortie, fin = [], []
    for v in ajouts:
        fin += ajouts[v]
    for x in ins:
        if op(x) == OP_VARIABLE and x[2] in ajouts:
            fin.append(x)
            continue
        if op(x) == OP_FUNCTION and fin:
            sortie += fin
            fin = []
        sortie.append(x)
    mots[3] = borne
    plat = mots[:5] + [m for x in sortie for m in x]
    return struct.pack(f"<{len(plat)}I", *plat), len(ajouts)


OP_DECORATE, OP_MEMBER_DECORATE, DECORATION_COHERENT = 71, 72, 23


def sans_coherent(donnees):
    """macOS : retire les décorations Coherent (gardant Volatile). En MSL 3.2, SPIRV-Cross en fait « coherent device »,
    sur lequel le compilateur Metal d'AMD plante (« Compiler encountered an internal error ») ; « volatile device »
    seul passe. Rend (octets, nombre retiré)."""
    mots = list(struct.unpack(f"<{len(donnees) // 4}I", donnees))
    sortie, n = mots[:5], 0
    for x in lire(mots):
        if (op(x) == OP_DECORATE and x[2] == DECORATION_COHERENT) or (op(x) == OP_MEMBER_DECORATE and x[3] == DECORATION_COHERENT):
            n += 1
        else:
            sortie += x
    return (struct.pack(f"<{len(sortie)}I", *sortie), n) if n else (donnees, 0)


def marquer_fichier(chemin):
    with open(chemin, "rb") as f:
        d = f.read()
    d2, n = marquer(d)
    d2, nc = sans_coherent(d2)
    if n or nc:
        with open(chemin, "wb") as f:
            f.write(d2)
    return n


if __name__ == "__main__":
    for c in sys.argv[1:]:
        print(c, marquer_fichier(c))
