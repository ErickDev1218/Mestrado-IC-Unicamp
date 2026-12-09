# Compile with: make        Clean with: make clean
#
# Caminho do Gurobi (configuravel):
#   GUROBI_HOME  diretorio da instalacao (o que contem include/ e lib/).
#                Se a variavel de ambiente GUROBI_HOME existir (como recomenda
#                o guia de instalacao do Gurobi), ela e usada; senao, usa-se a
#                instalacao mais recente em /Library/gurobi*/macos_universal2.
#   GUROBI_LIB   nome da biblioteca (gurobi130 para o Gurobi 13.0.x, gurobi120
#                para o 12.0.x, ...). Deduzido automaticamente de
#                $(GUROBI_HOME)/lib (libgurobi130.dylib -> gurobi130).
# Ambos podem ser definidos aqui ou na linha de comando, por exemplo:
#   make GUROBI_HOME=/Library/gurobi1303/macos_universal2 GUROBI_LIB=gurobi130
GUROBI_HOME ?= $(lastword $(sort $(wildcard /Library/gurobi*/macos_universal2)))
GUROBI_LIB  ?= $(patsubst lib%,%,$(basename $(notdir $(firstword $(sort $(filter-out \
               %_light.dylib %_light.so,$(wildcard $(GUROBI_HOME)/lib/libgurobi[0-9]*.dylib \
               $(GUROBI_HOME)/lib/libgurobi[0-9]*.so)))))))

CXX      = g++
CXXFLAGS = -O2 -std=c++17 -Wall -Wextra -I$(GUROBI_HOME)/include
LDFLAGS  = -L$(GUROBI_HOME)/lib -Wl,-rpath,$(GUROBI_HOME)/lib
LDLIBS   = -lgurobi_c++ -l$(GUROBI_LIB) -lm

SRCS = main.cpp binpacksolver.cpp colunas.cpp mestre.cpp pricing.cpp pricing_exato.cpp \
       bnp.cpp arredondamento.cpp
HDRS = binpacking.h binpacksolver.h colunas.h mestre.h pricing.h pricing_exato.h bnp.h \
       arredondamento.h

all: binpack

binpack: $(SRCS) $(HDRS)
	@test -n "$(GUROBI_LIB)" || { echo "Gurobi nao encontrado em '$(GUROBI_HOME)':" \
	  "ajuste GUROBI_HOME (e, se preciso, GUROBI_LIB) no inicio do Makefile."; exit 1; }
	$(CXX) $(CXXFLAGS) -o binpack $(SRCS) $(LDFLAGS) $(LDLIBS)

clean:
	rm -f binpack
