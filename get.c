#include <cjson/cJSON.h>
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// example from:
// https://dev.to/robertobutti/consuming-apis-in-c-a-practical-guide-for-modern-developers-465f

// Struct to hold response data
struct Memory {
  char *response;
  size_t size;
};

// Callback function to handle the data received from the API
static size_t ResponseCallback(void *contents, size_t size, size_t nmemb,
                               void *userp) {
  size_t totalSize = size * nmemb;
  struct Memory *mem = (struct Memory *)userp;

  // print out each package (respecting tcp sizes between 1300 to 1400 bytes
  // each)
  printf(". %zu %zu\n", size, nmemb);
  char *ptr = realloc(mem->response, mem->size + totalSize + 1);
  if (ptr == NULL) {
    printf("Not enough memory to allocate buffer.\n");
    return 0;
  }

  mem->response = ptr;
  memcpy(&(mem->response[mem->size]), contents, totalSize);
  mem->size += totalSize;
  mem->response[mem->size] = '\0';

  return totalSize;
}

int main() {
  CURL *curl;
  CURLcode res;
  struct Memory chunk;

  chunk.response = malloc(1); // Initialize memory
  chunk.size = 0;             // No data yet

  curl_global_init(CURL_GLOBAL_DEFAULT);
  curl = curl_easy_init();

  if (curl) {
    // Set URL of the API endpoint
    char type[] = "pokemon";
    char name[] = "ditto";
    char url[256];
    snprintf(url, sizeof(url), "https://pokeapi.co/api/v2/%s/%s", type, name);

    // Print the URL
    printf("URL: %s\n", url);

    // initializing libcurl

    // setting the URL
    curl_easy_setopt(curl, CURLOPT_URL, url);

    // Follow redirect
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    // Set callback function to handle response data
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ResponseCallback);

    // Pass the Memory struct to the callback function
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

    // Perform the HTTP GET request
    res = curl_easy_perform(curl);

    // Check for errors
    if (res != CURLE_OK) {
      fprintf(stderr, "curl_easy_perform() failed: %s\n",
              curl_easy_strerror(res));
    } else {
      printf("Response data size: %zu\n", chunk.size);

      printf("------------------ Pokemon Data ------------------ \n");

      // 1. Parse the raw string into a cJSON object tree
      cJSON *json = cJSON_Parse(chunk.response);
      if (json == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
          fprintf(stderr, "Error before: %s\n", error_ptr);
        }
      } else {
        // 2. Extract standard root-level fields (Name and ID)
        cJSON *name = cJSON_GetObjectItemCaseSensitive(json, "name");
        cJSON *id = cJSON_GetObjectItemCaseSensitive(json, "id");

        if (cJSON_IsString(name) && (name->valuestring != NULL)) {
          printf("Pokémon Name: %s\n", name->valuestring);
        }
        if (cJSON_IsNumber(id)) {
          printf("Pokedex ID:   %d\n", id->valueint);
        }

        // 3. Extract and loop through the "abilities" array
        cJSON *abilities = cJSON_GetObjectItemCaseSensitive(json, "abilities");
        if (cJSON_IsArray(abilities)) {
          printf("Abilities:   ");

          cJSON *ability_element = NULL;
          int first = 1;

          // Loop through each item in the abilities array
          cJSON_ArrayForEach(ability_element, abilities) {
            // Inside each item, there is another object called "ability"
            cJSON *ability_obj =
                cJSON_GetObjectItemCaseSensitive(ability_element, "ability");
            if (ability_obj != NULL) {
              // Inside "ability", grab the actual "name" string
              cJSON *ability_name =
                  cJSON_GetObjectItemCaseSensitive(ability_obj, "name");
              if (cJSON_IsString(ability_name) &&
                  (ability_name->valuestring != NULL)) {
                if (!first) {
                  printf(", ");
                }
                printf("%s", ability_name->valuestring);
                first = 0;
              }
            }
          }
          printf("\n");
        }

        // 4. Always delete the JSON object to prevent memory leaks!
        cJSON_Delete(json);
      }
      printf("----------------------------------------\n");
    }

    // Cleanup
    curl_easy_cleanup(curl);
  }

  // Free allocated memory
  free(chunk.response);

  curl_global_cleanup();
  return 0;
}
