#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <libgen.h> // Para a função basename

/*
 * Função de callback que o libcurl chama para escrever os dados recebidos.
 * Em vez de imprimir na tela (stdout), vamos escrever em um arquivo.
 */
static size_t write_data(void *ptr, size_t size, size_t nmemb, FILE *stream) {
    size_t written = fwrite(ptr, size, nmemb, stream);
    return written;
}

/*
 * Extrai o nome do arquivo da URL.
 * Ex: http://www.site.com/imagem.jpg -> imagem.jpg
 */
char* get_filename_from_url(const char *url) {
    // strrchr encontra a última ocorrência de '/'
    char *filename = strrchr(url, '/');
    if (filename) {
        // Avança o ponteiro para depois da '/'
        return filename + 1;
    }
    // Se não houver '/', salva como "index.html" (comportamento padrão)
    return "index.html";
}

int main(int argc, char *argv[]) {
    CURL *curl_handle;
    FILE *pagefile;
    
    if (argc < 2) {
        fprintf(stderr, "Uso: %s <URL>\n", argv[0]);
        return 1;
    }

    char *url = argv[1];
    char *filename = get_filename_from_url(url);

    if (strlen(filename) == 0) {
        filename = "index.html";
    }

    curl_global_init(CURL_GLOBAL_ALL);

    // Inicia uma sessão libcurl
    curl_handle = curl_easy_init();
    if (curl_handle) {
        // Abre o arquivo para escrita em modo binário ("wb")
        pagefile = fopen(filename, "wb");
        if (!pagefile) {
            fprintf(stderr, "Erro: Não foi possível criar o arquivo %s.\n", filename);
            curl_easy_cleanup(curl_handle);
            return 1;
        }

        // Configura a URL para onde a requisição será feita
        curl_easy_setopt(curl_handle, CURLOPT_URL, url);
        
        // Configura a função de callback para escrever os dados
        curl_easy_setopt(curl_handle, CURLOPT_WRITEFUNCTION, write_data);
        
        // Passa o nosso ponteiro de arquivo (pagefile) para a função de callback
        curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, pagefile);
        
        // Permite que o libcurl siga redirecionamentos (ex: http -> https)
        curl_easy_setopt(curl_handle, CURLOPT_FOLLOWLOCATION, 1L);

        // Executa a requisição
        CURLcode res = curl_easy_perform(curl_handle);

        // Fecha o arquivo
        fclose(pagefile);

        if (res != CURLE_OK) {
            fprintf(stderr, "Erro: curl_easy_perform() falhou: %s\n", curl_easy_strerror(res));
            remove(filename); // Remove o arquivo se o download falhou
        } else {
            // Verifica o código de status HTTP
            long http_code = 0;
            curl_easy_getinfo(curl_handle, CURLINFO_RESPONSE_CODE, &http_code);
            
            if (http_code == 200) {
                printf("Sucesso! Arquivo salvo como: %s\n", filename);
            } else {
                fprintf(stderr, "Erro: Servidor retornou código HTTP %ld\n", http_code);
                remove(filename); // Remove o arquivo se não for 200 OK
            }
        }

        // Limpa a sessão
        curl_easy_cleanup(curl_handle);
    }

    curl_global_cleanup();
    return 0;
}