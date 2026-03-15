#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include "cJSON.h"

typedef struct {
    char *data;
    size_t size;
} Memory;

typedef struct {
    int session_key;
    char country_name[64];
    char date_start[64];
} SessionInfo;

typedef struct {
    int driver_number;
    char full_name[128];
} DriverInfo;

typedef struct {
    int driver_number;
    int position;
} ResultInfo;

size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t real_size = size * nmemb;
    Memory *mem = (Memory *)userp;

    char *ptr = realloc(mem->data, mem->size + real_size + 1);
    if (!ptr) {
        return 0;
    }

    mem->data = ptr;
    memcpy(mem->data + mem->size, contents, real_size);
    mem->size += real_size;
    mem->data[mem->size] = '\0';

    return real_size;
}

int fetch_api(const char *url, Memory *chunk) {
    CURL *curl = curl_easy_init();
    if (!curl) return 0;

    chunk->data = malloc(1);
    chunk->size = 0;
    if (!chunk->data) {
        curl_easy_cleanup(curl);
        return 0;
    }
    chunk->data[0] = '\0';

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)chunk);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        printf("Request failed: %s\n", curl_easy_strerror(res));
        free(chunk->data);
        return 0;
    }

    return 1;
}

const char *find_driver_name(DriverInfo drivers[], int driver_count, int driver_number) {
    for (int i = 0; i < driver_count; i++) {
        if (drivers[i].driver_number == driver_number) {
            return drivers[i].full_name;
        }
    }
    return "Unknown Driver";
}

void sort_results(ResultInfo results[], int count) {
    for (int i = 0; i < count - 1; i++) {
        for (int j = i + 1; j < count; j++) {
            if (results[j].position < results[i].position) {
                ResultInfo temp = results[i];
                results[i] = results[j];
                results[j] = temp;
            }
        }
    }
}

int main(void) {
    int year;
    char url[256];
    Memory chunk;

    printf("Enter season year: ");
    scanf("%d", &year);

    snprintf(url, sizeof(url),
             "https://api.openf1.org/v1/sessions?year=%d&session_name=Race",
             year);

    if (!fetch_api(url, &chunk)) {
        return 1;
    }

    cJSON *root = cJSON_Parse(chunk.data);
    if (!root || !cJSON_IsArray(root)) {
        printf("Invalid session JSON.\n");
        free(chunk.data);
        cJSON_Delete(root);
        return 1;
    }

    SessionInfo sessions[64];
    int session_count = 0;
    int count = cJSON_GetArraySize(root);

    printf("\nRace Sessions for %d\n", year);
    printf("---------------------------------\n");

    for (int i = 0; i < count && session_count < 64; i++) {
        cJSON *item = cJSON_GetArrayItem(root, i);
        if (!cJSON_IsObject(item)) continue;

        cJSON *session_key = cJSON_GetObjectItemCaseSensitive(item, "session_key");
        cJSON *country_name = cJSON_GetObjectItemCaseSensitive(item, "country_name");
        cJSON *date_start = cJSON_GetObjectItemCaseSensitive(item, "date_start");

        if (cJSON_IsNumber(session_key) &&
            cJSON_IsString(country_name) &&
            cJSON_IsString(date_start)) {

            sessions[session_count].session_key = session_key->valueint;
            strncpy(sessions[session_count].country_name, country_name->valuestring, 63);
            strncpy(sessions[session_count].date_start, date_start->valuestring, 63);

            sessions[session_count].country_name[63] = '\0';
            sessions[session_count].date_start[63] = '\0';

            printf("%d - %s (%s)\n",
                   session_count + 1,
                   sessions[session_count].country_name,
                   sessions[session_count].date_start);

            session_count++;
        }
    }

    cJSON_Delete(root);
    free(chunk.data);

    if (session_count == 0) {
        printf("No race sessions found.\n");
        return 0;
    }

    int choice;
    printf("\nSelect a GP by number: ");
    scanf("%d", &choice);

    if (choice < 1 || choice > session_count) {
        printf("Invalid selection.\n");
        return 1;
    }

    int selected_session_key = sessions[choice - 1].session_key;

    DriverInfo drivers[32];
    int driver_count = 0;

    snprintf(url, sizeof(url),
             "https://api.openf1.org/v1/drivers?session_key=%d",
             selected_session_key);

    if (!fetch_api(url, &chunk)) {
        return 1;
    }

    root = cJSON_Parse(chunk.data);
    if (!root || !cJSON_IsArray(root)) {
        printf("Invalid drivers JSON.\n");
        free(chunk.data);
        cJSON_Delete(root);
        return 1;
    }

    count = cJSON_GetArraySize(root);
    for (int i = 0; i < count && driver_count < 32; i++) {
        cJSON *item = cJSON_GetArrayItem(root, i);
        if (!cJSON_IsObject(item)) continue;

        cJSON *driver_number = cJSON_GetObjectItemCaseSensitive(item, "driver_number");
        cJSON *full_name = cJSON_GetObjectItemCaseSensitive(item, "full_name");

        if (cJSON_IsNumber(driver_number) && cJSON_IsString(full_name)) {
            drivers[driver_count].driver_number = driver_number->valueint;
            strncpy(drivers[driver_count].full_name, full_name->valuestring, 127);
            drivers[driver_count].full_name[127] = '\0';
            driver_count++;
        }
    }

    cJSON_Delete(root);
    free(chunk.data);

    ResultInfo results[32];
    int result_count = 0;

    snprintf(url, sizeof(url),
             "https://api.openf1.org/v1/position?session_key=%d",
             selected_session_key);

    if (!fetch_api(url, &chunk)) {
        return 1;
    }

    root = cJSON_Parse(chunk.data);
    if (!root || !cJSON_IsArray(root)) {
        printf("Invalid position JSON.\n");
        free(chunk.data);
        cJSON_Delete(root);
        return 1;
    }

    count = cJSON_GetArraySize(root);

    for (int i = 0; i < count; i++) {
        cJSON *item = cJSON_GetArrayItem(root, i);
        if (!cJSON_IsObject(item)) continue;

        cJSON *driver_number = cJSON_GetObjectItemCaseSensitive(item, "driver_number");
        cJSON *position = cJSON_GetObjectItemCaseSensitive(item, "position");

        if (cJSON_IsNumber(driver_number) && cJSON_IsNumber(position)) {
            int num = driver_number->valueint;
            int pos = position->valueint;

            int found = 0;
            for (int j = 0; j < result_count; j++) {
                if (results[j].driver_number == num) {
                    results[j].position = pos;
                    found = 1;
                    break;
                }
            }

            if (!found && result_count < 32) {
                results[result_count].driver_number = num;
                results[result_count].position = pos;
                result_count++;
            }
        }
    }

    cJSON_Delete(root);
    free(chunk.data);

    sort_results(results, result_count);

    printf("\n%s GP Results\n", sessions[choice - 1].country_name);
    printf("--------------------------------------------------\n");

    for (int i = 0; i < result_count; i++) {
        const char *name = find_driver_name(drivers, driver_count, results[i].driver_number);
        printf("P%-2d - %s (#%d)\n",
               results[i].position,
               name,
               results[i].driver_number);
    }

    return 0;
}