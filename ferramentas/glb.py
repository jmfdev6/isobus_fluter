"""glb.py — ler e escrever arquivos glTF binários (.glb), só com a biblioteca padrão.

Segue a especificação aberta glTF 2.0 do Khronos Group:
https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html (seção "GLB File Format").
"""
import json
import struct

GLTF, JSON_, BIN = 0x46546C67, 0x4E4F534A, 0x004E4942


def ler(caminho):
    """Devolve (json, bytes do BIN)."""
    dados = open(caminho, "rb").read()
    magia, versao, _ = struct.unpack_from("<III", dados, 0)
    assert magia == GLTF and versao == 2, "não é um glTF 2.0 binário"
    pos, doc, binario = 12, None, b""
    while pos < len(dados):
        tamanho, tipo = struct.unpack_from("<II", dados, pos)
        pedaco = dados[pos + 8 : pos + 8 + tamanho]
        if tipo == JSON_:
            doc = json.loads(pedaco)
        elif tipo == BIN:
            binario = bytes(pedaco)
        pos += 8 + tamanho
    return doc, binario


def escrever(caminho, doc, binario):
    if binario:
        doc.setdefault("buffers", [{}])[0]["byteLength"] = len(binario)
    texto = json.dumps(doc, separators=(",", ":"), ensure_ascii=False).encode()
    texto += b" " * (-len(texto) % 4)  # pedaços alinhados em 4 bytes
    binario += b"\0" * (-len(binario) % 4)
    total = 12 + 8 + len(texto) + (8 + len(binario) if binario else 0)
    with open(caminho, "wb") as f:
        f.write(struct.pack("<III", GLTF, 2, total))
        f.write(struct.pack("<II", len(texto), JSON_) + texto)
        if binario:
            f.write(struct.pack("<II", len(binario), BIN) + binario)
