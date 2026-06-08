#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <dirent.h>
#include <ctype.h>  

#define PORT 8081
#define BUFFER_SIZE 8192

void url_decode(const char *src, char *dst) {
    char a, b;
    while (*src) {
        if ((*src == '%') && ((a = src[1]) && (b = src[2])) && (isxdigit((unsigned char)a) && isxdigit((unsigned char)b))) {
            if (a >= 'a') a -= 'a' - 'A';
            if (a >= 'A') a -= 'A' - 10;
            else a -= '0';
            if (b >= 'a') b -= 'a' - 'A';
            if (b >= 'A') b -= 'A' - 10;
            else b -= '0';
            *dst++ = 16 * a + b;
            src += 3;
        } else if (*src == '+') {
            *dst++ = ' ';
            src++;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

const char* get_content_type(const char *path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    if (strcasecmp(ext, ".txt") == 0) return "text/plain; charset=utf-8";
    if (strcasecmp(ext, ".html") == 0) return "text/html; charset=utf-8";
    if (strcasecmp(ext, ".jpg") == 0 || strcasecmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcasecmp(ext, ".png") == 0) return "image/png";
    if (strcasecmp(ext, ".mp3") == 0) return "audio/mpeg";
    if (strcasecmp(ext, ".wav") == 0) return "audio/wav";
    if (strcasecmp(ext, ".mp4") == 0) return "video/mp4";
    return "application/octet-stream";
}

int main() {
    int server_fd, client_fd;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);
    char buffer[BUFFER_SIZE] = {0};

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }
    listen(server_fd, 10);
    printf("File server đang chạy tại http://localhost:%d ...\n", PORT);

    while (1) {
        client_fd = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
        if (client_fd < 0) continue;

        memset(buffer, 0, BUFFER_SIZE);
        read(client_fd, buffer, BUFFER_SIZE - 1);

        char method[10] = {0}, raw_path[1024] = {0}, protocol[10] = {0};
        sscanf(buffer, "%s %s %s", method, raw_path, protocol);

        if (strcmp(method, "GET") == 0) {
            char decoded_path[1024];
            url_decode(raw_path, decoded_path);

            char local_path[2048];
            snprintf(local_path, sizeof(local_path), ".%s", decoded_path);

            struct stat path_stat;
            if (stat(local_path, &path_stat) != 0) {
                char *not_found = "HTTP/1.1 404 Not Found\r\nContent-Length: 9\r\n\r\nNot Found";
                write(client_fd, not_found, strlen(not_found));
            } 
            else if (S_ISDIR(path_stat.st_mode)) {
                DIR *dir = opendir(local_path);
                if (dir) {
                    struct dirent *entry;
                    char html[16384] = "<html><head><meta charset=\"utf-8\"><title>C File Browser</title></head><body>";
                    strcat(html, "<h2>Danh sách tập tin và thư mục:</h2><ul>");

                    if (strcmp(decoded_path, "/") != 0) {
                        strcat(html, "<li><a href=\"..\"><b>[.. Thư mục cha]</b></a></li>");
                    }

                    while ((entry = readdir(dir)) != NULL) {
                        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;

                        char full_sub_path[4096];
                        snprintf(full_sub_path, sizeof(full_sub_path), "%s/%s", local_path, entry->d_name);
                        
                        struct stat sub_stat;
                        stat(full_sub_path, &sub_stat);

                        char link_str[2048]; 
                        if (S_ISDIR(sub_stat.st_mode)) {
                            snprintf(link_str, sizeof(link_str), "<li><a href=\"%s%s/\"><b>%s/</b></a></li>", 
                                     strcmp(decoded_path, "/") == 0 ? "" : decoded_path, entry->d_name, entry->d_name);
                        } else {
                            snprintf(link_str, sizeof(link_str), "<li><a href=\"%s%s\"><i>%s</i></a></li>", 
                                     strcmp(decoded_path, "/") == 0 ? "/" : decoded_path, entry->d_name, entry->d_name);
                        }
                        strcat(html, link_str);
                    }
                    closedir(dir);
                    strcat(html, "</ul></body></html>");

                    char response_header[1024];
                    snprintf(response_header, sizeof(response_header), 
                             "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %ld\r\n\r\n", 
                             strlen(html));
                    
                    write(client_fd, response_header, strlen(response_header));
                    write(client_fd, html, strlen(html));
                }
            } 
            else if (S_ISREG(path_stat.st_mode)) {
                FILE *file = fopen(local_path, "rb");
                if (file) {
                    const char *type = get_content_type(local_path);
                    long file_size = path_stat.st_size;

                    char header[512];
                    snprintf(header, sizeof(header), "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %ld\r\n\r\n", type, file_size);
                    write(client_fd, header, strlen(header));

                    char file_buffer[BUFFER_SIZE];
                    int bytes_read;
                    while ((bytes_read = fread(file_buffer, 1, BUFFER_SIZE, file)) > 0) {
                        write(client_fd, file_buffer, bytes_read);
                    }
                    fclose(file);
                }
            }
        }
        close(client_fd);
    }
    close(server_fd);
    return 0;
}