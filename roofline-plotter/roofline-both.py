from mpl_toolkits.mplot3d import Axes3D
from matplotlib.collections import PolyCollection
import matplotlib.pyplot as plt
import matplotlib.patches as mpatches
from matplotlib import colors as mcolors
from matplotlib.backends.backend_pdf import PdfPages
import matplotlib.ticker as ticker

import numpy as np
import sys
import pylab
import re
import json
import math

##############################################
def get_color(point):
  if point["label"] == "Flat Mode":
    return "C0"
  elif point["label"] == "Flat Mode + prefetch":
    return "C1"
  elif point["label"] == "Cache Mode: 1.4GB lattice":
    return "C2"
  elif point["label"] == "Cache Mode: 27GB lattice":
    return "C3"
  else:
    print("need new color for \"" + point["label"] + "\"")
    sys.exit()

def get_marker(point):
  if point["prop"][1].lower() == "aos":
    return "X"
  elif point["prop"][1].lower() == "soa":
    return "o"
  elif point["prop"][1].lower() == "csoa":
    return "D"
  elif point["prop"][1].lower() == "caosoa":
    return "*"
  else:
    print("need new marker for \"" + point["prop"][1] + "\"")
    sys.exit()

def get_markersize(point):
  base=30
  if point["prop"][1].lower() == "aos":
    return base*1.2
  elif point["prop"][1].lower() == "soa":
    return base*1.2
  elif point["prop"][1].lower() == "csoa":
    return base*1
  elif point["prop"][1].lower() == "caosoa":
    return base*2
  else:
    print("need new markersize for \"" + point["prop"][1] + "\"")
    sys.exit()

def str_benchmark(benchmark):
  if benchmark == "taylor-green3D" or benchmark == "taylor-green2D":
    return "Taylor Green"
  elif benchmark == "couette-flow":
    return "Couette Flow"
##############################################

fig = plt.figure(figsize=(10, 8)); # Ajustei a altura para ficar mais proporcional
ax = plt.subplot(1,1,1)

def set_size(w,h, ax=None):
  """ w, h: width, height in inches """
  if not ax: ax=plt.gca()
  l = ax.figure.subplotpars.left
  r = ax.figure.subplotpars.right
  t = ax.figure.subplotpars.top
  b = ax.figure.subplotpars.bottom
  figw = float(w)/(r-l)
  figh = float(h)/(t-b)
  ax.figure.set_size_inches(figw, figh)

ax.grid(color="#dddddd", zorder=-1)
ax.set_xlabel("Arithmetic Intensity (FLOP/Byte)", fontsize=15)
ax.set_ylabel("Performance (GFLOP/s)", fontsize=15)

##########################################################
################# Architecture Specific ##################

processors = [
    {
        "name": "A64FX (HBM2)",
        "peak_gflops": 3072.0,
        "bandwidth": 1024.0,
        "color": "#1f77b4", # Azul
        "style": "-"
    },
    {
        "name": "AMD 7742 (DDR4)",
        "peak_gflops": 4608.0,
        "bandwidth": 204.8,
        "color": "#d62728", # Vermelho
        "style": "-"
    }
]

##########################################################

##########################################################
##################### Plot settings ######################

# Roofline window: Rect (x0, x1, y0, y1)
# Ajustado x0 para 0.01 para pegar a diagonal desde baixo
window_rect = [0.01, 10000, 0.1, 10000]

##########################################################


##########################################################
########################## Data ##########################

# Dados comentados ou vazios conforme seu original
AI_v = {}
datapoints = []

##########################################################
# Lógica de Plotagem dos Rooflines (Modificada)
##########################################################

for proc in processors:
    peak = proc["peak_gflops"]
    bw = proc["bandwidth"]

    # Ponto de inflexão (Ridge Point): Onde a memória encontra a computação
    # Intensidade Aritmética (x) = GFLOPs / GB/s
    ridge_point_x = peak / bw

    # Coordenadas X: Do início da janela até o inflexão, e depois até o fim da janela
    x_roof = [window_rect[0], ridge_point_x, window_rect[1]*10]

    # Coordenadas Y:
    # y = x * bw (na diagonal, limitado pelo início da janela)
    # y = peak (na horizontal)
    y_roof = [window_rect[0] * bw, peak, peak]

    # Plotagem da linha completa
    ax.loglog(x_roof, y_roof,
              linewidth=2.0,
              linestyle=proc["style"],
              color=proc["color"],
              label=proc["name"],
              zorder=5)

    # Anotação da Banda de Memória (na parte diagonal)
    # Posicionamos o texto um pouco antes do ponto de inflexão
    text_x = ridge_point_x / 10
    text_y = text_x * bw * 1.2

    # Só anota se estiver dentro da janela visível
    if text_x > window_rect[0]:
        ax.annotate(f"{bw} GB/s", (text_x, text_y),
                    fontsize=10, rotation=31,
                    rotation_mode='anchor',
                    color=proc["color"], ha='right', va='bottom')

    # Anotação do Pico de Computação (na parte horizontal)
    ax.text(window_rect[1]/1.5, peak * 1.1,
            f"{peak} GFLOPs",
            ha="right", fontsize=10, color=proc["color"])

##########################################################
# Lógica de Plotagem dos Pontos (Benchmarks)
##########################################################

for benchmark in AI_v:
  AI = AI_v[benchmark]
  print(benchmark)
  print(AI)

  plt.axvline(x=AI, dashes=[10, 10, 3, 10], linewidth=0.4, color="#aaaaaa")

  ax.text(
    AI/1.15, window_rect[2]*1.24,
    str_benchmark(benchmark),
    fontsize=12,
    rotation=90,
    va="bottom",
    color="k")

i = 0
for point in datapoints:
  AI = AI_v[point["type"]]

  ax.scatter(AI, point["GFLOPs"], marker=get_marker(point), s=get_markersize(point), color=get_color(point),
    zorder=100)

  if i < 4:
    ax.plot([], [], linestyle="", marker=get_marker(point), ms=get_markersize(point)/6, color="black", label=point["prop"][1])
  if i % 4 == 0:
    ax.plot([], [], linestyle="", marker="s", color=get_color(point), label=point["label"])

  i += 1

set_size(6,4)

ax.set_xlim(window_rect[0], window_rect[1])
ax.set_ylim(window_rect[2], window_rect[3])

# Formatadores de eixos
# ax.yaxis.set_major_formatter(ticker.FuncFormatter(lambda y,pos: ('{{:.{:1d}f}}'.format(int(np.maximum(-np.log10(y),0)))).format(y)))
# ax.xaxis.set_major_formatter(ticker.FuncFormatter(lambda y,pos: ('{{:.{:1d}f}}'.format(int(np.maximum(-np.log10(y),0)))).format(y)))

# Legenda Geral
plt.legend(loc="lower right", fontsize=10)

fig_ratio = 2
fig_dimension = 7

plt.tight_layout()
# plt.get_current_fig_manager().full_screen_toggle()
set_size(fig_dimension * fig_ratio, fig_dimension)
plt.savefig("output/roofline-both.png")
plt.show()

pp = PdfPages("output/roofline-both.pdf")
pp.savefig(fig)
pp.close()
