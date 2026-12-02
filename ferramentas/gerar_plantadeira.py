"""gerar_plantadeira.py — gera pacotes/cena/assets/plantadeira.glb a partir de caixas e cilindros.

Modelo autoral, feito só por este script (nenhum arquivo de terceiros). Uma plantadeira
genérica de 16 linhas a 0,57 m (9,144 m de barra, como o DDOP do seeder_example):
  - barra porta-ferramentas, cabeçalho até o engate e duas rodas de transporte;
  - em cada linha: braço, disco de corte, roda limitadora, "corpo pote i" (o depósito de
    semente, que a cena pinta de verde ou vermelho) e "tampa i".
Eixos do glTF 2.0: X = direita, Y = cima, Z = frente (para o trator). Origem: centro
das linhas, no chão. Unidades em metros.

    python3 ferramentas/gerar_plantadeira.py
"""
import math
import pathlib
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import glb  # noqa: E402

DESTINO = pathlib.Path(__file__).parent.parent / "pacotes" / "cena" / "assets" / "plantadeira.glb"
LINHAS, ESPACAMENTO = 16, 9.144 / 16
CABECALHO = 2.8  # da barra de linhas até o pino do engate (Engate.engateABarra no geo.dart)

MATERIAIS = {
    "pintura": [0.72, 0.05, 0.04, 1],  # vermelho, como o trator
    "aco": [0.55, 0.56, 0.58, 1],
    "borracha": [0.05, 0.05, 0.05, 1],
    "pote": [0.85, 0.05, 0.05, 1],  # a cena troca pelo verde/vermelho das seções
    "tampa": [0.12, 0.12, 0.13, 1],
}


def caixa(sx, sy, sz):
    """Uma caixa centrada na origem: (posições, normais, índices), faces com normal própria."""
    pos, nor, idx = [], [], []
    for eixo in range(3):
        for sinal in (-1, 1):
            n = [0, 0, 0]
            n[eixo] = sinal
            u, v = (eixo + 1) % 3, (eixo + 2) % 3
            base = len(pos)
            for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = [0, 0, 0]
                p[eixo], p[u], p[v] = sinal * 0.5, a * 0.5, b * 0.5
                pos.append([p[0] * sx, p[1] * sy, p[2] * sz])
                nor.append(n)
            quad = [0, 1, 2, 0, 2, 3] if sinal > 0 else [0, 2, 1, 0, 3, 2]
            idx += [base + q for q in quad]
    return pos, nor, idx


def cilindro(raio, largura, lados=20):
    """Um cilindro deitado, eixo em X (como uma roda), centrado na origem."""
    pos, nor, idx = [], [], []
    for i in range(lados):
        a0, a1 = 2 * math.pi * i / lados, 2 * math.pi * (i + 1) / lados
        base = len(pos)
        for a in (a0, a1):
            y, z = math.cos(a), math.sin(a)
            for x in (-largura / 2, largura / 2):
                pos.append([x, y * raio, z * raio])
                nor.append([0, y, z])
        idx += [base, base + 2, base + 1, base + 1, base + 2, base + 3]
    for lado in (-1, 1):  # as tampas
        centro = len(pos)
        pos.append([lado * largura / 2, 0, 0])
        nor.append([lado, 0, 0])
        for i in range(lados + 1):
            a = 2 * math.pi * i / lados
            pos.append([lado * largura / 2, math.cos(a) * raio, math.sin(a) * raio])
            nor.append([lado, 0, 0])
        for i in range(lados):
            t = [centro, centro + 1 + i, centro + 2 + i]
            idx += t if lado > 0 else [t[0], t[2], t[1]]
    return pos, nor, idx


class Modelo:
    def __init__(self):
        self.binario = bytearray()
        self.doc = {
            "asset": {"version": "2.0", "generator": "ferramentas/gerar_plantadeira.py"},
            "scene": 0,
            "scenes": [{"nodes": []}],
            "nodes": [],
            "meshes": [],
            "materials": [],
            "accessors": [],
            "bufferViews": [],
            "buffers": [{"byteLength": 0}],
        }
        self.material = {}
        for nome, cor in MATERIAIS.items():
            self.material[nome] = len(self.doc["materials"])
            self.doc["materials"].append(
                {"name": nome, "pbrMetallicRoughness": {"baseColorFactor": cor, "metallicFactor": 0.2, "roughnessFactor": 0.6}}
            )
        self.geometrias = {}

    def _vista(self, dados, alvo):
        while len(self.binario) % 4:
            self.binario.append(0)
        self.doc["bufferViews"].append({"buffer": 0, "byteOffset": len(self.binario), "byteLength": len(dados), "target": alvo})
        self.binario += dados
        return len(self.doc["bufferViews"]) - 1

    def _acessor(self, valores, tipo):
        if tipo == "VEC3":
            dados = b"".join(struct.pack("<3f", *v) for v in valores)
            a = {"componentType": 5126, "type": "VEC3", "count": len(valores),
                 "min": [min(v[i] for v in valores) for i in range(3)], "max": [max(v[i] for v in valores) for i in range(3)]}
            a["bufferView"] = self._vista(dados, 34962)
        else:
            dados = struct.pack(f"<{len(valores)}I", *valores)
            a = {"componentType": 5125, "type": "SCALAR", "count": len(valores), "bufferView": self._vista(dados, 34963)}
        self.doc["accessors"].append(a)
        return len(self.doc["accessors"]) - 1

    def _geometria(self, chave, fabrica):
        if chave not in self.geometrias:
            pos, nor, idx = fabrica()
            self.geometrias[chave] = (self._acessor(pos, "VEC3"), self._acessor(nor, "VEC3"), self._acessor(idx, "SCALAR"))
        return self.geometrias[chave]

    def peca(self, nome, geometria, material, onde):
        # cada peça tem a sua malha (a cena troca o material de um pote sem mexer nos outros),
        # mas peças iguais dividem os mesmos dados de vértice
        p, n, i = geometria
        self.doc["meshes"].append({"name": nome, "primitives": [
            {"attributes": {"POSITION": p, "NORMAL": n}, "indices": i, "material": self.material[material]}]})
        self.doc["nodes"].append({"name": nome, "mesh": len(self.doc["meshes"]) - 1, "translation": list(onde)})
        self.doc["scenes"][0]["nodes"].append(len(self.doc["nodes"]) - 1)

    def caixa(self, nome, tamanho, material, onde):
        self.peca(nome, self._geometria(("caixa",) + tuple(tamanho), lambda: caixa(*tamanho)), material, onde)

    def cilindro(self, nome, raio, largura, material, onde):
        self.peca(nome, self._geometria(("cil", raio, largura), lambda: cilindro(raio, largura)), material, onde)


def main():
    m = Modelo()
    largura = LINHAS * ESPACAMENTO
    # a estrutura
    m.caixa("barra", (largura + 0.3, 0.16, 0.16), "pintura", (0, 0.85, 0.55))
    m.caixa("barra traseira", (largura + 0.1, 0.1, 0.1), "pintura", (0, 1.0, -0.25))
    for x in (-1.2, 1.2):  # o cabeçalho em "A", da barra ao pino
        dx = -x
        comprimento = math.hypot(dx, CABECALHO - 0.55)
        angulo = math.atan2(dx, CABECALHO - 0.55)
        m.caixa(f"cabecalho {'esquerdo' if x < 0 else 'direito'}", (0.12, 0.12, comprimento), "pintura",
                (x / 2, 0.75, (0.55 + CABECALHO) / 2))
        no = m.doc["nodes"][-1]
        no["rotation"] = [0, math.sin(angulo / 2), 0, math.cos(angulo / 2)]
    m.caixa("pino do engate", (0.2, 0.08, 0.3), "aco", (0, 0.7, CABECALHO))
    for x in (-2.0, 2.0):  # rodas de transporte
        m.cilindro("roda transporte", 0.42, 0.3, "borracha", (x, 0.42, 1.25))
        m.caixa("suporte roda", (0.1, 0.5, 0.1), "pintura", (x, 0.75, 1.0))
    # as linhas, da esquerda (-X) para a direita
    for i in range(LINHAS):
        x = -largura / 2 + ESPACAMENTO * (i + 0.5)
        m.caixa(f"braco {i + 1}", (0.08, 0.08, 0.6), "pintura", (x, 0.6, 0.25))
        m.cilindro(f"disco {i + 1}", 0.2, 0.03, "aco", (x, 0.2, 0.1))
        m.cilindro(f"roda limitadora {i + 1}", 0.17, 0.08, "borracha", (x + 0.07, 0.17, -0.15))
        m.caixa(f"corpo pote {i + 1}", (0.34, 0.5, 0.42), "pote", (x, 1.2, 0.0))
        m.caixa(f"tampa {i + 1}", (0.38, 0.06, 0.46), "tampa", (x, 1.48, 0.0))
    glb.escrever(DESTINO, m.doc, bytes(m.binario))
    print(f"{DESTINO} pronto: {len(m.doc['nodes'])} peças")


if __name__ == "__main__":
    main()
