# --- Variáveis do Compilador ---

# O compilador que vamos usar
CC = gcc

# Flags do compilador:
# -Wall -Wextra = Ativa (quase) todos os avisos (warnings). Ótima prática!
# -g           = Inclui informações de debug (para usar com gdb)
# -O2          = Nível de otimização (opcional, mas bom para "produção")
CFLAGS = -Wall -Wextra -g -O2

# --- Variáveis de Linker (Bibliotecas) ---

# Bibliotecas necessárias para o navegador
# (-lcurl = linkar com a biblioteca libcurl)
LDFLAGS_NAVEGADOR = -lcurl

# O servidor não precisa de bibliotecas extras

# --- Alvos (Targets) ---

# O alvo "all" é o padrão. 
# Ele será executado quando você digitar apenas "make".
# Ele depende dos alvos "meu_navegador" e "meu_servidor".
all: meu_navegador meu_servidor

# Alvo para compilar o cliente (navegador)
# Depende do arquivo .c
meu_navegador: meu_navegador_curl.c
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS_NAVEGADOR)
	@echo "Cliente [meu_navegador] compilado com sucesso!"

# Alvo para compilar o servidor
# Depende do arquivo .c
meu_servidor: meu_servidor.c
	$(CC) $(CFLAGS) $^ -o $@
	@echo "Servidor [meu_servidor] compilado com sucesso!"

# Alvo "clean" para limpar os arquivos executáveis
# Muito útil para forçar uma recompilação do zero.
clean:
	rm -f meu_navegador meu_servidor *.o
	@echo "Arquivos compilados removidos!"

# Declara alvos que não geram arquivos com o mesmo nome
.PHONY: all clean