def SCM(A, n):
    if n == -1:
        return 0,0 # max_global, max_suf
    
    ant_max_global, ant_max_suf = SCM(A,n-1)
    
    novo_max_suf = max(0, ant_max_suf + A[n])
    
    max_global = max(ant_max_suf, novo_max_suf)
    
    return max_global, novo_max_suf
        
        
def SCM_par_soma(A, n):
    # Caso base: vetor vazio
    if n == -1:
        max_seq_par = 0
        max_suf_par = 0
        max_suf_impar = -float('inf')  # Não existe sufixo ímpar no vetor vazio
        return max_seq_par, max_suf_par, max_suf_impar

    # Hipótese de Indução: supomos o problema resolvido para o prefixo A[0...n-1]
    max_seq_par, ant_suf_par, ant_suf_impar = SCM_par_soma(A, n - 1)

    x = A[n]

    # Passo Indutivo: calcular os novos sufixos terminando em A[n]
    if x % 2 == 0:  # x é par
        # Novo par: ou estende o par anterior, ou começa só com x, ou 0 (se ficar negativo)
        novo_suf_par = max(0, ant_suf_par + x, x)
        
        # Novo ímpar: só pode estender o ímpar anterior (se existia)
        novo_suf_impar = ant_suf_impar + x if ant_suf_impar != -float('inf') else -float('inf')

    else:  # x é ímpar
        # Novo par: precisa de um ímpar anterior para fechar (ímpar + ímpar = par)
        if ant_suf_impar != -float('inf'):
            novo_suf_par = max(0, ant_suf_impar + x)
        else:
            novo_suf_par = 0

        # Novo ímpar: ou estende o par anterior, ou começa sozinho com x
        novo_suf_impar = max(x, ant_suf_par + x)

    # Atualiza a melhor subsequência contígua par global vista até agora
    max_seq_par = max(max_seq_par, novo_suf_par)

    return max_seq_par, novo_suf_par, novo_suf_impar
        
        
def SCM_par(A, n):
    if n == -1: #Caso de vetor vazio
        max_seq_par = 0 # Não ha valores e 0 é par
        max_suf_par = 0 # Mesma coisa
        max_suf_impar = -float('inf') # Representa que não existe a menor soma impar
        
        return max_seq_par, max_suf_par, max_suf_impar

        
    #Por HI, eu sei resolver problemas menores e obter as melhores sequencias
    max_seq_par, ant_suf_par, ant_suf_impar = SCM_par(A, n-1)
    
    #Agora preciso adicionar o n-esimo termo na sequencia
    
    x = A[n]
    
    # par + par = par
    # impar + par = impar 
    # impar + impar = par
        
    if x % 2 == 0: # o valor atual é par
        novo_suf_par = max(0, ant_suf_par + x, x)
        
        if ant_suf_impar != -float('inf'):
            novo_suf_impar = ant_suf_par + x
        else:
            novo_suf_impar = -float('inf')
    else: # o valor atual é impar
        if ant_suf_impar != -float('inf'):
            novo_suf_par = max(0, ant_suf_impar + x)
        else:
            novo_suf_par = 0
            
        novo_suf_impar = max(0, ant_suf_par, x)
        
    max_seq_par = max(novo_suf_par, max_seq_par)
    
    return max_seq_par, novo_suf_par, novo_suf_impar
        
        
# HI: Suponha que sabemos encontrar SCM_mult de vetores menores que n-1        
def SCM_mult(A, n):
    if(n == -1): # Vetor vazio tem mult = 1
        max_global = 1
        max_suf = 1
        min_suf = 1
        return max_global, max_suf, min_suf
    
    ant_max_global, ant_max_suf, ant_min_suf = SCM_mult(A, n-1)
    
    x = A[n]
    
    values = (x, ant_max_suf * x, ant_min_suf * x)
    
    max_suf = max(values)
    min_suf = min(values)
    
    max_global = max(max_suf, ant_max_global)
    
    return max_global, max_suf, min_suf
    
        
A = [1,2,3,4, -100,1000,-1000,1000,1]
print(SCM(A,8))


def SCM_par_final(A, n):
    if n == -1:
        i = 0
        j = -1
        k_p = 0
        k_i = 0
        MaxSeq = 0
        MaxSuf_p = 0
        MaxSuf_i = -float('inf')
        
        return i,j,k_p,k_i,MaxSeq,MaxSuf_p,MaxSuf_i
    
    i,j,k_p,k_i,MaxSeq,MaxSuf_p,MaxSuf_i = SCM_par_v6(A, n-1)
    
    x = A[n]
    
    if x % 2 == 0:
        MaxSuf_p = MaxSuf_p + x # P + P
        MaxSuf_i = MaxSuf_i + x # I + P
    else: 
        aux = MaxSuf_p
        MaxSuf_p = MaxSuf_i + x # I + I
        MaxSuf_i = aux + x # P + I 
        k_p,k_i = k_i, k_p
        
    if MaxSuf_p < 0:
        k_p = n+1
        MaxSuf_p = 0
    
    if MaxSuf_p > MaxSeq:
        MaxSeq = MaxSuf_p
        j = n
        i = k_p
    
    return i,j,k_p,k_i,MaxSeq,MaxSuf_p,MaxSuf_i


def SCC(A, n):
    if n == 0:
        return 0, 0, 0 
        
    i, j, k = SCC(A, n - 1)

    if A[n] > A[n - 1]:
        maior_sequencia_ij = j - i + 1
        maior_sequencia_atual = n - k + 1
        
        if maior_sequencia_atual > maior_sequencia_ij:
            return k, n, k
        else:
            return i, j, k
    else:
        return i, j, n