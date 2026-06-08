#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define PORT 8080
#define BUFFER_SIZE 8192

void get_param_value(const char *query, const char *param_name, char *output) {
    output[0] = '\0';
    char search_str[64];
    sprintf(search_str, "%s=", param_name);
    char *start = strstr(query, search_str);
    if (start) {
        start += strlen(search_str);
        char *end = strchr(start, '&');
        if (end) {
            strncpy(output, start, end - start);
            output[end - start] = '\0';
        } else {
            strcpy(output, start);
        }
    }
}

void handle_calculation(const char *query_or_body, char *html_response) {
    char a_str[32] = "0", b_str[32] = "0", op[32] = "add";
    get_param_value(query_or_body, "a", a_str);
    get_param_value(query_or_body, "b", b_str);
    get_param_value(query_or_body, "op", op);

    double a = atof(a_str);
    double b = atof(b_str);
    double result = 0;
    char result_str[128];
    char op_char = '+';

    if (strcmp(op, "add") == 0) { result = a + b; op_char = '+'; sprintf(result_str, "%.2f %c %.2f = %.2f", a, op_char, b, result); }
    else if (strcmp(op, "sub") == 0) { result = a - b; op_char = '-'; sprintf(result_str, "%.2f %c %.2f = %.2f", a, op_char, b, result); }
    else if (strcmp(op, "mul") == 0) { result = a * b; op_char = '*'; sprintf(result_str, "%.2f %c %.2f = %.2f", a, op_char, b, result); }
    else if (strcmp(op, "div") == 0) {
        op_char = '/';
        if (b != 0) {
            result = a / b;
            sprintf(result_str, "%.2f %c %.2f = %.2f", a, op_char, b, result);
        } else {
            strcpy(result_str, "Lỗi: Không thể chia cho 0!");
        }
    } else {
        strcpy(result_str, "Chưa thực hiện phép tính nào hoặc toán tử không hợp lệ.");
    }

    char html_body[4096];
    snprintf(html_body, sizeof(html_body),
        "<html><head><meta charset=\"utf-8\"><title>Máy tính C HTTP</title></head>"
        "<body>"
        "<h2>HTTP</h2>"
        "<form method=\"GET\" action=\"/\">"
        "<h3>GET:</h3>"
        "<input type=\"number\" name=\"a\" required> "
        "<select name=\"op\"><option value=\"add\">+</option><option value=\"sub\">-</option><option value=\"mul\">*</option><option value=\"div\">/</option></select> "
        "<input type=\"number\" name=\"b\" required> "
        "<button type=\"submit\">Tính GET</button>"
        "</form>"
        "<form method=\"POST\" action=\"/\">"
        "<h3>POST:</h3>"
        "<input type=\"number\" name=\"a\" required> "
        "<select name=\"op\"><option value=\"add\">+</option><option value=\"sub\">-</option><option value=\"mul\">*</option><option value=\"div\">/</option></select> "
        "<input type=\"number\" name=\"b\" required> "
        "<button type=\"submit\">Tính POST</button>"
        "</form>"
        "<hr><h3>Kết quả phép tính:</h3>"
        "<p style=\"font-size: 20px; color: red;\">%s</p>"
        "</body></html>", result_str);

    sprintf(html_response,
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html; charset=utf-8\r\n"
            "Content-Length: %ld\r\n"
            "\r\n"
            "%s", strlen(html_body), html_body);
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

    bind(server_fd, (struct sockaddr *)&address, sizeof(address));
    listen(server_fd, 10);
    printf("Calculator server đang chạy tại http://localhost:%d ...\n", PORT);
    while (1) {
        client_fd = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
        memset(buffer, 0, BUFFER_SIZE);
        read(client_fd, buffer, BUFFER_SIZE);

        char response[BUFFER_SIZE * 2] = {0};

        if (strncmp(buffer, "GET", 3) == 0) {
            char method[10], path[1024], protocol[10];
            sscanf(buffer, "%s %s %s", method, path, protocol);
            
            char *query = strchr(path, '?');
            if (query) {
                handle_calculation(query + 1, response);
            } else {
                handle_calculation("", response); 
            }
        } 
        else if (strncmp(buffer, "POST", 4) == 0) {
            char *body = strstr(buffer, "\r\n\r\n");
            if (body) {
                body += 4; 
                handle_calculation(body, response);
            }
        }
        write(client_fd, response, strlen(response));
        close(client_fd);
    }
    close(server_fd);
    return 0;
}