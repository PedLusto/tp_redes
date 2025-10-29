CLIENTE E SERVIDOR HTTP EM C
============================

Este projeto contém implementações simples, em C puro, de um cliente HTTP (navegador de linha de comando) e um servidor HTTP (servidor de arquivos).

Estes programas foram criados para fins educacionais, para demonstrar o funcionamento básico do protocolo HTTP, o uso de sockets POSIX e o uso da biblioteca libcurl.


--- ARQUIVOS NO PROJETO ---

* meu_servidor.c: O código-fonte do servidor HTTP.
* meu_navegador_curl.c: O código-fonte do cliente HTTP (usa libcurl).
* Makefile: O arquivo de automação para compilar ambos os programas.
* README.md: O arquivo explicativo em formato Markdown.
* README.txt: Este arquivo.


--- PRÉ-REQUISITOS ---

Antes de compilar, você precisa garantir que tem as dependências necessárias.

* Para o Servidor (meu_servidor):
    Nenhuma dependência externa. Apenas um compilador C (como gcc) e as bibliotecas padrão do Linux/POSIX.

* Para o Cliente (meu_navegador):
    A biblioteca libcurl. Você pode instalá-la em sistemas baseados em Debian/Ubuntu com:

        sudo apt-get install libcurl4-openssl-dev


--- COMPILAÇÃO ---

Com o Makefile presente, a compilação é muito simples. Abra um terminal no diretório do projeto e use os seguintes comandos:

* Para compilar ambos (cliente e servidor):
    
        make
    
    ou
    
        make all

* Para compilar apenas o servidor:
    
        make meu_servidor

* Para compilar apenas o cliente (navegador):
    
        make meu_navegador

* Para limpar os arquivos executáveis:
    
        make clean


--- COMO USAR ---

1. O Servidor (meu_servidor)
------------------------------

O servidor serve arquivos de um diretório específico da sua máquina. Ele roda na porta 8080 por padrão.

Funcionalidades:
* Serve arquivos estáticos (HTML, CSS, JPG, PDF, etc.).
* Se um diretório for solicitado e ele contiver um index.html, esse arquivo será retornado.
* Se um diretório for solicitado e não houver index.html, uma lista de arquivos e pastas será retornada.
* Possui proteção contra ataques de Path Traversal (não permite acesso a arquivos fora do diretório raiz especificado).

Execução:

    ./meu_servidor <caminho_para_o_diretorio_raiz>

Exemplo:

1.  Crie um diretório para seu site:
    
        mkdir ~/meusite
        echo "<h1>Olá, mundo!</h1>" > ~/meusite/index.html
        echo "Este é um arquivo PDF de teste" > ~/meusite/documento.pdf

2.  Inicie o servidor apontando para esse diretório:
    
        ./meu_servidor ~/meusite

3.  Acesse no seu navegador (Chrome, Firefox, etc):
    * http://localhost:8080/ (mostrará o index.html)
    * http://localhost:8080/documento.pdf (disponibilizará o arquivo)


2. O Cliente (meu_navegador)
------------------------------

O cliente (navegador) baixa um arquivo de uma URL e o salva no diretório atual.

Execução:

    ./meu_navegador <URL_completa>

Exemplos:

* Baixando um arquivo da web:
    
        ./meu_navegador http://www.google.com/favicon.ico
    
    Resultado: Salvará o arquivo favicon.ico no diretório atual.

* Testando contra o seu próprio servidor (requer que o meu_servidor esteja rodando):
    
        ./meu_navegador http://localhost:8080/documento.pdf
    
    Resultado: Baixará o arquivo documento.pdf do seu servidor local.

* Testando um erro 404:
    
        ./meu_navegador http://localhost:8080/arquivo_inexistente.txt
    
    Resultado: Exibirá uma mensagem de erro "Servidor retornou código HTTP 404".