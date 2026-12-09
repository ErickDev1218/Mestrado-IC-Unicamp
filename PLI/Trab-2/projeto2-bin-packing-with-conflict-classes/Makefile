# Compilar: make          Limpar: make clean
#
# Caminho da instalacao do Gurobi: o diretorio que contem include/ e lib/
# (por exemplo /opt/gurobi1301/linux64 ou /Library/gurobi1303/macos_universal2).
# Se a variavel de ambiente GUROBI_HOME estiver definida, ela e usada.
# Tambem pode ser passada na linha de comando: make GUROBI_HOME=/caminho
GUROBI_HOME ?= /Library/gurobi1303/macos_universal2

# Biblioteca do Gurobi (libgurobiXYZ.so / libgurobiXYZ.dylib). Por padrao e
# detectada automaticamente em $(GUROBI_HOME)/lib; para fixar uma versao:
# make GUROBI_LIB=gurobi130
GUROBI_LIB ?= $(patsubst lib%,%,$(basename $(notdir $(firstword \
                $(filter-out %_light.so %_light.dylib, \
                $(wildcard $(GUROBI_HOME)/lib/libgurobi[0-9]*.so \
                           $(GUROBI_HOME)/lib/libgurobi[0-9]*.dylib))))))

CXX      = g++
CXXFLAGS = -O2 -std=c++17 -Wall -Wextra -I$(GUROBI_HOME)/include
LDFLAGS  = -L$(GUROBI_HOME)/lib -Wl,-rpath,$(GUROBI_HOME)/lib
LDLIBS   = -l$(GUROBI_LIB) -lm

SRCS = main.cpp binpacksolver.cpp branchandprice.cpp
HDRS = binpacking.h binpacksolver.h branchandprice.h

all: binpack

binpack: $(SRCS) $(HDRS)
	@if [ -z "$(GUROBI_LIB)" ]; then \
	  echo "Biblioteca do Gurobi nao encontrada em $(GUROBI_HOME)/lib."; \
	  echo "Use: make GUROBI_HOME=/caminho/do/gurobi"; exit 1; fi
	$(CXX) $(CXXFLAGS) -o binpack $(SRCS) $(LDFLAGS) $(LDLIBS)

clean:
	rm -f binpack

.PHONY: all clean
