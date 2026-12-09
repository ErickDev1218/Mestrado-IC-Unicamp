
#=============================================================================
# Probably, you will need to change the attribution of the following variables:
# LEMON_HOME
#
# The Gurobi's folder is automatically detected and set in GUROBI_HOME.
#=============================================================================
# 
# if your operational system is OSX (e.g., for mac computers)
ifeq ($(shell uname), Darwin)
        $(info )
        $(info *)
        $(info *     Makefile for MAC OS environment)
        $(info *)
	PLATFORM = mac64
	CPPSTDLIB = -stdlib=libc++
	CC      = g++
	CC_ARGS    = -m64 -O2 -ferror-limit=2 -Wall -std=c++11 -D_GLIBCXX_USE_CXX11_ABI=0
	CC_LIB   = -lm -lpthread $(CPPSTDLIB)

	# if your operational system is Linux
else
        $(info )
        $(info *)
        $(info *     Makefile for LINUX environment)
        $(info *)
	PLATFORM = linux64
	CC      = g++
	CC_ARGS    = -m64 -O2 -Wall -std=c++11 -D_GLIBCXX_USE_CXX11_ABI=0
	CC_LIB   = -lm -lpthread
endif

#================= LEMON =====================================================
# if you have the Lemon package installed in a specific folder, change the
# following line (most probably, if you installed the lemon library using
# the script Install-Lemon-in-subfolder.bash, you will not need to change anything
# (perhaps the lemon version). In my environment, I already have the variable
# LEMON_HOME with the Lemon folder.

ifndef LEMON_HOME
	LEMON_HOME = ./lemon/lemon-1.3.1
endif
LEMON_INC  = -I$(LEMON_HOME)/include
LEMON_LIB  = -L$(LEMON_HOME)/lib   -lemon 

#================= GUROBI =====================================================
# If Gurobi is installed, there is a program called gurobi_cl that can be used to
# detect the version and used to find the Gurobi's folder.
GUROBI_DOT_VERSION := $(shell gurobi_cl --version | cut -d' ' -f4 | head -n 1)
GUROBI_MAJOR_RELEASE := $(shell echo $(GUROBI_DOT_VERSION) | cut -d'.' -f1)
GUROBI_MINOR_RELEASE := $(shell echo $(GUROBI_DOT_VERSION) | cut -d'.' -f2)
GUROBI_TECH_RELEASE := $(shell echo $(GUROBI_DOT_VERSION) | cut -d'.' -f3)
GUROBI_VERSION = $(GUROBI_MAJOR_RELEASE)$(GUROBI_MINOR_RELEASE)$(GUROBI_TECH_RELEASE)
GUROBI_FLAGVERSION = $(GUROBI_MAJOR_RELEASE)$(GUROBI_MINOR_RELEASE)
GUROBI_HOME = /Library/gurobi$(GUROBI_VERSION)/macos_universal2
GUROBI_INC = -I$(GUROBI_HOME)/include
GUROBI_LIB = -L$(GUROBI_HOME)/lib  -lgurobi_c++ -lgurobi$(GUROBI_FLAGVERSION) 

#================= HOME OF THIS LIBRARY ====================================
THISLIB_HOME = .
THISLIB_INC = $(THISLIB_HOME)/include
THISLIB_LIB = $(THISLIB_HOME)/lib
THISLIB_SRC = $(THISLIB_HOME)/src
THISLIB_OBJ = $(THISLIB_HOME)/obj
THISLIB_BIN = $(THISLIB_HOME)/bin

# print some folder's contents to see if they are ok
$(info * -------------------------------)
$(info * Some important library paths:)
$(info *)
$(info * GUROBI_HOME = $(GUROBI_HOME))
$(info * LEMON_HOME  = $(LEMON_HOME))
$(info *)
$(info * -------------------------------)



#---------------------------------------------
# define includes and libraries
INC = $(GUROBI_INC)  $(LEMON_INC) -I$(THISLIB_INC) 
LIB = $(CC_LIB) $(GUROBI_LIB) $(LEMON_LIB) -L$(THISLIB_LIB) $(CPPSTDLIB)

_MLS = mygraphlib.cpp geompack.cpp myutils.cpp mycolor.cpp deprecated.cpp
_MLO = $(_MLS:.cpp=.o)
MYLIB_SRC = $(patsubst %,$(THISLIB_SRC)/%,$(_MLS))
MYLIB_OBJ = $(patsubst %,$(THISLIB_OBJ)/%,$(_MLO))

# Routines that don't need Gurobi
_EX_WITHOUT_GUROBI = ex_shortestpath.cpp ex_greedycoloring.cpp ex_graphtable.cpp ex_mycolor.cpp ex_visualcolors.cpp ex_basics_graph.cpp generate_cflp.cpp generate_random_euclidean_graph.cpp generate_random_graph.cpp generate_bipartite_vertex_cover.cpp generate_triangulated_digraph.cpp generate_triangulated_graph.cpp generate_steiner_file.cpp ex_viewgraph.cpp ex_viewdigraph.cpp  
# generate_pickup_delivery_digraph.cpp generate_instance_pli_projeto1.cpp pli-projeto1.cpp generate_instance_pli_projeto2.cpp pli-projeto2.cpp

# Routines that need Gurobi
_EX_WITH_GUROBI = ex_steiner_undirected.cpp ex_coloring.cpp  ex_fractional_packing.cpp ex_knapsack.cpp ex_tsp.cpp ex_tsp_mtz.cpp ex_cvrp.cpp ex_fractional_tsp.cpp  ex_steiner_directed.cpp  ex_kpaths.cpp ex_cflp.cpp ex_bipartite_matching.cpp ex_bipartite_matching2.cpp ex_perfect_matching_general_graphs.cpp ex_viewgraph.cpp ex_viewdigraph.cpp ex_vertex_cover_in_bipartite_graph.cpp
# ex_pickup_delivery.cpp

_EX = $(_EX_WITHOUT_GUROBI) $(_EX_WITH_GUROBI)
_OB = $(_EX:.cpp=.o)
_BN = $(_EX:.cpp=.e)

# complete the EX's names with the path
EXAMPLES_SRC = $(patsubst %,$(THISLIB_SRC)/%,$(_EX))
EXAMPLES_OBJ = $(patsubst %,$(THISLIB_OBJ)/%,$(_OB))
EXAMPLES_BIN = $(patsubst %,$(THISLIB_BIN)/%,$(_BN))

all: $(EXAMPLES_OBJ) $(EXAMPLES_BIN) $(EXAMPLES_SRC) $(MYLIB_SRC) $(MYLIB_OBJ) $(THISLIB_LIB)/mylib.a


$(THISLIB_LIB)/mylib.a: $(MYLIB_SRC) $(MYLIB_OBJ)
	#libtool -o $@ $(MYLIB_OBJ)
	ar cru $@ $(MYLIB_OBJ)

$(THISLIB_BIN)/%.e: $(THISLIB_OBJ)/%.o $(THISLIB_LIB)/mylib.a
	$(CC) $(CC_ARGS) $^ -o $@ $(LIB) $(INC) 

$(THISLIB_OBJ)/%.o: $(THISLIB_SRC)/%.cpp
	$(CC) $(CC_ARGS) -c $^ -o $@ $(INC) 


clean:
	rm -f $(THISLIB_HOME)/*~ $(THISLIB_BIN)/*.e $(THISLIB_OBJ)/*.o $(THISLIB_LIB)/*.a $(THISLIB_SRC)/*~ $(THISLIB_INC)/*~ 
