#include <vector>
#include <iostream>
#include <cmath>
#include <utility>
using namespace std;

void print(vector<int>& A){
    for(int i = 0; i < A.size(); i++){
        cout << A[i] << " ";
    }
    cout << endl;
}

void reverse_insertion(vector<int>& A){
    for(int j = 1; j < A.size(); j++){
        int chave = A[j];
        int i = j - 1;
        while (i >= 0 && A[i] < chave){
            A[i + 1] = A[i];
            i -= 1;
        }
        A[i + 1] = chave;
    }
}

int busca_linear(vector<int>& A, int v){
    for(int i = 0; i < A.size(); i++){
        if(A[i] == v){
            return v;
        }
    }
    return -1;
}

void selection_sort(vector<int>& A, int n){
    for(int i = 0; i < n - 1; i++){
        int min = A[i];
        int min_index = i;
        for(int j = i; j < n; j++){
            if(A[j] < min){
                min = A[j];
                min_index = j;
            }
        }
        A[min_index] = A[i];
        A[i] = min;
    }
}

void swap(vector<int>& A, int i, int k){
    int aux = A[i];
    A[i] = A[k];
    A[k] = aux;
}

void recursive_insertion_sort(vector<int>& A, int n){
    if(n == 2){
        if(A[0] > A[1]){
            swap(A, 0, 1);
        }
        return;
    }
    
    recursive_insertion_sort(A, n - 1);
    
    int chave = A[n-1];
    int i = n-2;
    for(; i >= 0 && chave < A[i]; i--){
        A[i + 1] = A[i];
    }
    
    A[i + 1] = chave;
}

void merge(vector<int>& A, int p, int q, int r){
    int n1 = q - p + 1;
    int n2 = r - q;
    
    vector<int> f1(n1);
    vector<int> f2(n2);
    
    for(int i = 0; i < n1; i++){
        f1[i] = A[p + i];
    }
    
    for(int i = 0; i < n2; i++){
        f2[i] = A[i + q + 1];
    }
    
    int i = 0; // Iterador para f1
    int k = 0; // Iterador para f2
    int j = p; // Iterador para A
    
    while(i < n1 && k < n2){
        if(f1[i] <= f2[k]){
            A[j] = f1[i];
            i++;
            j++;
        }else{
            A[j] = f2[k];
            k++;
            j++;
        }
    }
    
    while(i < n1){
        A[j] = f1[i];
        i++;
        j++;
    }
    
    while(k < n2){
        A[j] = f2[k];
        k++;
        j++;
    }
}

void merge_sort(vector<int>& A, int p, int r){
    if(p < r){
        int q = (p + r) / 2;
        merge_sort(A, p, q);
        merge_sort(A, q+1, r);
        merge(A,p,q,r);
    }
}

void hanoi_solver(int n, char T1, char T2, char T3){
    if(n == 1){
        cout << "Mova o disco " << n << " da torre " << T1 << " para a torre " << T3 << endl;
        return;
    }
    hanoi_solver(n-1, T1, T3, T2);
    cout << "Mova o disco " << n << " da torre " << T1 << " para a torre " << T3 << endl;
    hanoi_solver(n-1, T2, T1, T3);
    
}

// Recebe um vetor ordenado e retorna o indice de v, se v estiver
// em A, caso contrário retorna -1
int busca_binaria(vector<int>& A, int v, int p, int r){
    
    if(p <= r){
        int q = (p + r) / 2; // Calcula o ponto médio
        if(A[q] == v){
            return q;
        }else if(A[q] > v){
            return busca_binaria(A, v, p, q-1);
        }
        
        return busca_binaria(A, v, q+1, r);
    }
    
    return -1;
}

bool find_sum(vector<int> A, int v){
    
    merge_sort(A, 0, A.size()-1);
    
    int i = 0;
    int k = A.size()-1;
    
    while(i < k){
        if(A[i] + A[k] == v){
            return true;
        }else if(A[i] + A[k] > v){
            k--;
        }else{
            i++;
        }
    }
    
    return false;
}

vector<int> soma_binaria(vector<int> A, vector<int> B){
    
    vector<int> C (A.size() + 1, -1);
    int carry = 0;
    
    for(int i = A.size() - 1; i >= 0; i--){
        
        int elem = A[i] + B[i] + carry;
        
        C[i+1] = elem % 2;
        
        carry = floor(elem/2);
    }
    
    C[0] = carry;
    
    return C;
}

void converte_base_seis(vector<int>& A, int n){
    int j = n - 1;
    int decimal = 0;
    
    for(int i = 0; i < n; i++){
        decimal += A[i] * pow(6, j);
        j -= 1;
    }
    
    int d = decimal;
    vector<int> B(ceil(log2(d)));
    for(int i = B.size() - 1; i >= 0; i--){
        B[i] = d % 2;
        d = d / 2;
    }

    // do{
    //     B.push_back(d % 2);
    //     d = d / 2;
    // }while(d > 0);

    // int acc = 0;
    // int k = 0;
    // for(int i = 0; i < B.size(); i++){
    //     acc += B[i] * pow(2,k);
    //     k+=1;
    // }

    print(B);
    // cout << acc << " - " << decimal << endl;
}

int calc_poli(vector<int>& A, int x, int n){
    if(n == 0){
        return A[n];
    }

    int v = calc_poli(A,x, n-1); // Suponha por HI que isso resolve o subproblema

    int res = v + (A[n] * pow(x,n));

    return res;

}

pair<int,int> calc_poli_v2(vector<int>& A, int x, int n){
    if(n == 0){
        pair<int,int> x = {A[0],1};
        return x;
    }

    pair<int, int> v = calc_poli_v2(A, x, n-1); // Agora eu recebo o valor do polinomio e o valor de de x^{n-1}

    int pot = v.second * x;

    pair<int, int> res = {v.first + A[n] * pot, pot};

    return res;
}

int hanoi(int A, char from, char aux, char to){
    if(A == 1){ // Se eu só tenho 1 disco, eu o movo diretamente para onde quero e realizo apenas 1 movimento
        return 1; // Um único movimento
    }

    //Se eu tenho mais de um disco, eu suponho, por HI, que eu sei mover n-1 discos em ordem correta para qualquer uma das torres usando outra como auxiliar.

    int count = 0;

    count += hanoi(A-1, from, to, aux); // Usando a HI para mover os discos para a torre aux.

    // Agora eu tenho apenas 1 disco na torre atual, o resto está na torre aux e eu posso move-lo para a torre final livremente.
    count += 1;

    // Usa a HI dnv para mover os discos para a torre final
    count += hanoi(A-1, aux, from, to);

    return count;
}

// Recebe uma sequencia de numeros e retorna
// uma subsequencia de numeros consecutivos
// cujo a soma eh par com o maior valor possivel
vector<int> SCM_par(vector<int>& A, int n){
    // Caso base: unico elemento eh o menor
    if(n == 0){
        vector<int> x = {1,1,1,0,0};
    }
}


int main()
{
    // 3 discos e 3 torres;
    cout << hanoi(7,'A','B','C') << endl;
}


