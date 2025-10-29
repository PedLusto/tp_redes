#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <dirent.h>     // Para listar diretórios
#include <sys/wait.h>   // Para waitpid()
#include <signal.h>     // Para signal()
#include <limits.h>     // Para PATH_MAX

#define PORT 8080
#define BUFFER_SIZE 4096

// O diretório raiz que o servidor irá servir.
// Usar uma variável global simplifica o exemplo.
char *root_dir_global;
char resolved_root_dir[PATH_MAX]; // Caminho absoluto e canônico

// --- Protótipos das Funções ---
void handle_connection(int client_socket);
void serve_file(int client_socket, const char *filepath);
void serve_directory_listing(int client_socket, const char *dirpath, const char *url_path);
void send_error(int client_socket, int status_code, const char *status_message);
const char* get_mime_type(const char *filename);
void sigchld_handler(int s);

// --- Função Principal (main) ---
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Uso: %s <diretorio_raiz>\n", argv[0]);
        exit(1);
    }

    // Armazena o caminho raiz
    root_dir_global = argv[1];

    // *** CHECAGEM DE SEGURANÇA VITAL ***
    // Obtém o caminho absoluto e canônico do diretório raiz.
    // Isso resolve links simbólicos e ".." para que possamos comparar depois.
    if (realpath(root_dir_global, resolved_root_dir) == NULL) {
        perror("Erro: Diretório raiz inválido");
        exit(1);
    }
    printf("Servidor raiz resolvido para: %s\n", resolved_root_dir);


    int server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);

    // Configura o handler para "limpar" processos filhos (zumbis)
    struct sigaction sa;
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
        exit(1);
    }

    // 1. Criar o socket
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        perror("Erro ao criar socket");
        exit(1);
    }

    // Permite que o socket seja reutilizado imediatamente (evita "Address already in use")
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 2. Configurar o endereço do servidor
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY; // Aceita conexões em qualquer IP
    server_addr.sin_port = htons(PORT);

    // 3. Bind (associar) o socket ao endereço e porta
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Erro de bind");
        exit(1);
    }

    // 4. Listen (ouvir) por conexões
    if (listen(server_socket, 10) < 0) {
        perror("Erro de listen");
        exit(1);
    }

    printf("Servidor HTTP ouvindo na porta %d...\n", PORT);
    printf("Servindo arquivos de: %s\n", resolved_root_dir);

    // 5. Loop principal (Aceitar e Tratar conexões)
    while (1) {
        client_socket = accept(server_socket, (struct sockaddr *)&client_addr, &client_len);
        if (client_socket < 0) {
            perror("Erro de accept");
            continue; // Continua para a próxima conexão
        }

        printf("Conexão aceita de: %s\n", inet_ntoa(client_addr.sin_addr));

        // Cria um processo filho para lidar com a conexão
        pid_t pid = fork();
        if (pid < 0) {
            perror("Erro no fork");
            close(client_socket);
        } else if (pid == 0) {
            // --- Processo Filho ---
            close(server_socket); // O filho não precisa do socket do servidor
            handle_connection(client_socket);
            close(client_socket);
            exit(0); // Termina o processo filho
        } else {
            // --- Processo Pai ---
            close(client_socket); // O pai não precisa do socket do cliente
        }
    }

    close(server_socket);
    return 0;
}

// Handler para limpar processos zumbis
void sigchld_handler(int s) {
    (void)s; // Evita warning de "unused parameter"
    // waitpid() com WNOHANG limpa qualquer filho que tenha terminado
    while(waitpid(-1, NULL, WNOHANG) > 0);
}

// Lida com uma única conexão de cliente
void handle_connection(int client_socket) {
    char buffer[BUFFER_SIZE];
    char method[16], url_path[2048], protocol[16];

    // Lê a requisição do cliente
    int n = read(client_socket, buffer, BUFFER_SIZE - 1);
    if (n <= 0) return; // Erro ou conexão fechada
    buffer[n] = '\0';

    // Faz o parsing básico da primeira linha (ex: "GET /index.html HTTP/1.1")
    if (sscanf(buffer, "%s %s %s", method, url_path, protocol) < 3) {
        send_error(client_socket, 400, "Bad Request");
        return;
    }

    // Só aceitamos o método GET
    if (strcmp(method, "GET") != 0) {
        send_error(client_socket, 501, "Not Implemented");
        return;
    }

    // --- Lógica de Caminho e Segurança ---
    
    // Constrói o caminho completo no sistema de arquivos
    char local_path[PATH_MAX];
    snprintf(local_path, sizeof(local_path), "%s%s", resolved_root_dir, url_path);

    // Trata o caso especial do path ser "/", que pode não ser pego pelo realpath
    if (strcmp(url_path, "/") == 0) {
         snprintf(local_path, sizeof(local_path), "%s/index.html", resolved_root_dir);
    } else if (url_path[strlen(url_path) - 1] == '/') {
        // Se for um diretório /subdir/, remove a barra final para o stat
        local_path[strlen(local_path) - 1] = '\0';
    }

    // Obtém o caminho canônico do *arquivo solicitado*
    char resolved_requested_path[PATH_MAX];
    if (realpath(local_path, resolved_requested_path) == NULL) {
        // Se o realpath falhar, o arquivo/dir não existe
        // Mas e se o pedido for por um diretório (ex: /) e index.html não existe?
        // Precisamos checar o diretório primeiro.
        
        // Vamos checar o diretório *sem* o index.html
        snprintf(local_path, sizeof(local_path), "%s%s", resolved_root_dir, url_path);
        if (realpath(local_path, resolved_requested_path) == NULL) {
            send_error(client_socket, 404, "Not Found");
            return;
        }
    }
    
    // *** CHECAGEM DE SEGURANÇA VITAL (Path Traversal) ***
    // Verifica se o caminho resolvido do arquivo pedido AINDA ESTÁ
    // DENTRO do diretório raiz do servidor.
    if (strncmp(resolved_requested_path, resolved_root_dir, strlen(resolved_root_dir)) != 0) {
        // Ex: Raiz é /home/user/site
        // Pedido: /../etc/passwd
        // Resolvido: /etc/passwd
        // /etc/passwd NÃO começa com /home/user/site. Bloqueia!
        send_error(client_socket, 403, "Forbidden");
        return;
    }

    // Checa o que é o caminho (arquivo, diretório, etc)
    struct stat path_stat;
    if (stat(resolved_requested_path, &path_stat) != 0) {
        send_error(client_socket, 404, "Not Found");
        return;
    }

    if (S_ISDIR(path_stat.st_mode)) {
        // É um diretório.
        // 1. Tentar servir o index.html dentro dele
        char index_path[PATH_MAX];
        snprintf(index_path, sizeof(index_path), "%s/index.html", resolved_requested_path);
        
        struct stat index_stat;
        if (stat(index_path, &index_stat) == 0 && S_ISREG(index_stat.st_mode)) {
            // Encontrou o index.html!
            printf("Servindo index.html para o diretório: %s\n", url_path);
            serve_file(client_socket, index_path);
        } else {
            // 2. Não tem index.html. Listar o diretório.
            printf("Listando diretório: %s\n", url_path);
            serve_directory_listing(client_socket, resolved_requested_path, url_path);
        }
    } else if (S_ISREG(path_stat.st_mode)) {
        // É um arquivo regular.
        printf("Servindo arquivo: %s\n", url_path);
        serve_file(client_socket, resolved_requested_path);
    } else {
        // Não é nem diretório nem arquivo (link simbólico, etc)
        send_error(client_socket, 403, "Forbidden");
    }
}

// Envia o conteúdo de um arquivo para o cliente
void serve_file(int client_socket, const char *filepath) {
    FILE *fp = fopen(filepath, "rb"); // "rb" = read binary
    if (fp == NULL) {
        send_error(client_socket, 404, "Not Found");
        return;
    }

    // Pega o tamanho do arquivo
    struct stat file_stat;
    stat(filepath, &file_stat);
    long filesize = file_stat.st_size;

    const char *mime = get_mime_type(filepath);
    char buffer[BUFFER_SIZE];

    // Envia os Cabeçalhos HTTP
    sprintf(buffer, "HTTP/1.1 200 OK\r\n");
    write(client_socket, buffer, strlen(buffer));

    sprintf(buffer, "Content-Type: %s\r\n", mime);
    write(client_socket, buffer, strlen(buffer));

    sprintf(buffer, "Content-Length: %ld\r\n", filesize);
    write(client_socket, buffer, strlen(buffer));

    sprintf(buffer, "Connection: close\r\n\r\n"); // \r\n\r\n = fim dos cabeçalhos
    write(client_socket, buffer, strlen(buffer));

    // Envia o Corpo (payload)
    size_t n;
    while ((n = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
        if (write(client_socket, buffer, n) != n) {
            // Erro ao escrever no socket, aborta
            break;
        }
    }

    fclose(fp);
}

// Gera e envia uma página HTML com a listagem do diretório
void serve_directory_listing(int client_socket, const char *dirpath, const char *url_path) {
    DIR *d = opendir(dirpath);
    if (d == NULL) {
        send_error(client_socket, 500, "Internal Server Error");
        return;
    }

    // Vamos construir o corpo HTML em um buffer grande
    char body[8192] = {0};
    char line[1024];

    // Cabeçalho da página
    sprintf(line, "<html><head><title>Index of %s</title></head>"
                  "<body><h1>Index of %s</h1><hr><ul>",
            url_path, url_path);
    strcat(body, line);

    // Link para o diretório pai (se não for a raiz)
    if (strcmp(url_path, "/") != 0) {
        strcat(body, "<li><a href=\"..\">Parent Directory</a></li>");
    }

    // Loop pelos arquivos
    struct dirent *entry;
    while ((entry = readdir(d)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Checa se é um diretório para adicionar a barra "/"
        char entry_path[PATH_MAX];
        snprintf(entry_path, sizeof(entry_path), "%s/%s", dirpath, entry->d_name);
        struct stat entry_stat;
        stat(entry_path, &entry_stat);
        const char *slash = S_ISDIR(entry_stat.st_mode) ? "/" : "";

        // Garante que o URL path termine com /
        char url_prefix[2048];
        strcpy(url_prefix, url_path);
        if (url_prefix[strlen(url_prefix) - 1] != '/') {
            strcat(url_prefix, "/");
        }

        sprintf(line, "<li><a href=\"%s%s%s\">%s%s</a></li>", 
                url_prefix, entry->d_name, slash, entry->d_name, slash);
        strcat(body, line);
    }
    closedir(d);

    strcat(body, "</ul><hr></body></html>");

    // Agora envia a resposta completa
    char header[BUFFER_SIZE];
    sprintf(header, "HTTP/1.1 200 OK\r\n");
    write(client_socket, header, strlen(header));

    sprintf(header, "Content-Type: text/html\r\n");
    write(client_socket, header, strlen(header));

    sprintf(header, "Content-Length: %ld\r\n", strlen(body));
    write(client_socket, header, strlen(header));

    sprintf(header, "Connection: close\r\n\r\n");
    write(client_socket, header, strlen(header));

    // Envia o corpo
    write(client_socket, body, strlen(body));
}

// Envia uma resposta de erro (404, 403, 501, etc)
void send_error(int client_socket, int status_code, const char *status_message) {
    char buffer[BUFFER_SIZE];
    char body[1024];

    // Corpo HTML simples
    sprintf(body, "<html><body><h1>%d %s</h1></body></html>", status_code, status_message);

    // Cabeçalhos
    sprintf(buffer, "HTTP/1.1 %d %s\r\n", status_code, status_message);
    write(client_socket, buffer, strlen(buffer));

    sprintf(buffer, "Content-Type: text/html\r\n");
    write(client_socket, buffer, strlen(buffer));

    sprintf(buffer, "Content-Length: %ld\r\n", strlen(body));
    write(client_socket, buffer, strlen(buffer));

    sprintf(buffer, "Connection: close\r\n\r\n");
    write(client_socket, buffer, strlen(buffer));

    // Corpo
    write(client_socket, body, strlen(body));

    printf("Enviando erro %d: %s\n", status_code, status_message);
}

// Função muito simples para adivinhar o tipo do arquivo (MIME type)
const char* get_mime_type(const char *filename) {
    const char *dot = strrchr(filename, '.');
    if (!dot) return "application/octet-stream";
    if (strcmp(dot, ".html") == 0) return "text/html";
    if (strcmp(dot, ".css") == 0) return "text/css";
    if (strcmp(dot, ".js") == 0) return "application/javascript";
    if (strcmp(dot, ".jpg") == 0) return "image/jpeg";
    if (strcmp(dot, ".jpeg") == 0) return "image/jpeg";
    if (strcmp(dot, ".png") == 0) return "image/png";
    if (strcmp(dot, ".gif") == 0) return "image/gif";
    if (strcmp(dot, ".pdf") == 0) return "application/pdf";
    if (strcmp(dot, ".txt") == 0) return "text/plain";
    return "application/octet-stream"; // Padrão
}