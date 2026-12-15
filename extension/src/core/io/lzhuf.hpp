#pragma once

#include "core/io/reader.hpp"

namespace boulon::lzhuf {

// Compression LZ + Huffman adaptatif utilisée par X-Ray pour les chunks marqués
// « compressés » (bit 31 de l'identifiant). Voir docs/formats/chunks.md.
//
// Le flux commence par la taille décompressée (u32 petit-boutiste), suivie du flux de bits.

// Décompresse. Lève FormatError si le flux est manifestement invalide.
Bytes decompress(ByteView input);

// Compresse dans un flux que decompress (et le moteur) savent relire. La sortie n'est pas
// forcément identique, octet par octet, à celle des outils de GSC : la recherche des
// répétitions diffère.
Bytes compress(ByteView input);

} // namespace boulon::lzhuf
