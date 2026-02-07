/*
 * dictionary.c - CLI dictionary lookup using dictionaryapi.dev
 *
 * Features:
 *   -a, --all   Show all meanings and definitions
 *   -j, --json  Print raw JSON response (for scripting)
 *
 * Build (Ubuntu):
 *   gcc -O2 -Wall -Wextra -pedantic dictionary.c -o dictionary -lcurl -ljson-c
 *
 * Examples:
 *   ./dictionary hello
 *   ./dictionary -a hello
 *   ./dictionary -j hello | jq
 *   ./dictionary -a "ice cream"
 */

#include <curl/curl.h>
#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>

#define BASE_URL "https://api.dictionaryapi.dev/api/v2/entries/en/%s"

struct MemoryStruct {
    char *memory;
    size_t size;
};

static size_t WriteMemoryCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    struct MemoryStruct *mem = (struct MemoryStruct *)userp;

    char *ptr = realloc(mem->memory, mem->size + realsize + 1);
    if (!ptr) {
        fprintf(stderr, "Error: out of memory (realloc returned NULL)\n");
        return 0;
    }

    mem->memory = ptr;
    memcpy(mem->memory + mem->size, contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = '\0';

    return realsize;
}

static const char *get_string_field(struct json_object *obj, const char *key) {
    struct json_object *tmp = NULL;
    if (!obj) return NULL;
    if (!json_object_object_get_ex(obj, key, &tmp)) return NULL;
    return json_object_get_string(tmp);
}

/* dictionaryapi.dev "not found" response is often an object:
 * { "title":"No Definitions Found", "message":"...", "resolution":"..." }
 */
static int print_not_found_if_present(struct json_object *root) {
    if (!root) return 0;
    if (!json_object_is_type(root, json_type_object)) return 0;

    const char *title = get_string_field(root, "title");
    const char *message = get_string_field(root, "message");
    const char *resolution = get_string_field(root, "resolution");

    if (title && strstr(title, "No Definitions Found")) {
        fprintf(stderr, "%s\n", title);
        if (message)    fprintf(stderr, "%s\n", message);
        if (resolution) fprintf(stderr, "%s\n", resolution);
        return 1;
    }
    return 0;
}

static void print_definition_block(struct json_object *def_obj, int def_index) {
    if (!def_obj || !json_object_is_type(def_obj, json_type_object)) return;

    const char *definition = get_string_field(def_obj, "definition");
    const char *example    = get_string_field(def_obj, "example");

    if (definition) {
        printf("  %d) %s\n", def_index, definition);
    } else {
        printf("  %d) (definition missing)\n", def_index);
    }

    if (example && *example) {
        printf("     Example: %s\n", example);
    }

    // Synonyms/antonyms are arrays; print a small handful if present
    struct json_object *syn = NULL;
    if (json_object_object_get_ex(def_obj, "synonyms", &syn) &&
        json_object_is_type(syn, json_type_array) &&
        json_object_array_length(syn) > 0) {
        printf("     Synonyms: ");
        int n = json_object_array_length(syn);
        int limit = n > 6 ? 6 : n;
        for (int i = 0; i < limit; i++) {
            const char *s = json_object_get_string(json_object_array_get_idx(syn, i));
            printf("%s%s", s ? s : "", (i == limit - 1) ? "" : ", ");
        }
        if (n > limit) printf(", ...");
        printf("\n");
    }

    struct json_object *ant = NULL;
    if (json_object_object_get_ex(def_obj, "antonyms", &ant) &&
        json_object_is_type(ant, json_type_array) &&
        json_object_array_length(ant) > 0) {
        printf("     Antonyms: ");
        int n = json_object_array_length(ant);
        int limit = n > 6 ? 6 : n;
        for (int i = 0; i < limit; i++) {
            const char *a = json_object_get_string(json_object_array_get_idx(ant, i));
            printf("%s%s", a ? a : "", (i == limit - 1) ? "" : ", ");
        }
        if (n > limit) printf(", ...");
        printf("\n");
    }
}

static int parse_and_print_top(const char *json_response) {
    struct json_object *root = json_tokener_parse(json_response);
    if (!root) {
        fprintf(stderr, "Error: unable to parse JSON\n");
        return 2;
    }

    if (print_not_found_if_present(root)) {
        json_object_put(root);
        return 3;
    }

    if (!json_object_is_type(root, json_type_array) || json_object_array_length(root) <= 0) {
        fprintf(stderr, "Error: unexpected JSON shape (expected array)\n");
        json_object_put(root);
        return 2;
    }

    struct json_object *entry = json_object_array_get_idx(root, 0);
    const char *word = entry ? get_string_field(entry, "word") : NULL;

    struct json_object *meanings = NULL;
    if (!entry || !json_object_object_get_ex(entry, "meanings", &meanings) ||
        !json_object_is_type(meanings, json_type_array) ||
        json_object_array_length(meanings) <= 0) {
        fprintf(stderr, "No meanings found.\n");
        json_object_put(root);
        return 3;
    }

    struct json_object *meaning0 = json_object_array_get_idx(meanings, 0);
    const char *pos = meaning0 ? get_string_field(meaning0, "partOfSpeech") : NULL;

    struct json_object *definitions = NULL;
    if (!meaning0 || !json_object_object_get_ex(meaning0, "definitions", &definitions) ||
        !json_object_is_type(definitions, json_type_array) ||
        json_object_array_length(definitions) <= 0) {
        fprintf(stderr, "No definitions found.\n");
        json_object_put(root);
        return 3;
    }

    struct json_object *def0 = json_object_array_get_idx(definitions, 0);
    const char *definition = def0 ? get_string_field(def0, "definition") : NULL;

    printf("Word: %s\n", word ? word : "(unknown)");
    printf("Part of Speech: %s\n", pos ? pos : "(unknown)");
    printf("Definition: %s\n", definition ? definition : "(unknown)");

    json_object_put(root);
    return 0;
}

static int parse_and_print_all(const char *json_response) {
    struct json_object *root = json_tokener_parse(json_response);
    if (!root) {
        fprintf(stderr, "Error: unable to parse JSON\n");
        return 2;
    }

    if (print_not_found_if_present(root)) {
        json_object_put(root);
        return 3;
    }

    if (!json_object_is_type(root, json_type_array)) {
        fprintf(stderr, "Error: unexpected JSON shape (expected array)\n");
        json_object_put(root);
        return 2;
    }

    int entries_len = json_object_array_length(root);
    if (entries_len <= 0) {
        fprintf(stderr, "No results.\n");
        json_object_put(root);
        return 3;
    }

    // Some words have multiple entries (variants, etymologies). Print them all.
    for (int e = 0; e < entries_len; e++) {
        struct json_object *entry = json_object_array_get_idx(root, e);
        if (!entry || !json_object_is_type(entry, json_type_object)) continue;

        const char *word = get_string_field(entry, "word");
        printf("%sEntry %d: %s\n", (e == 0 ? "" : "\n"), e + 1, word ? word : "(unknown)");

        // Phonetics (optional)
        struct json_object *phonetics = NULL;
        if (json_object_object_get_ex(entry, "phonetics", &phonetics) &&
            json_object_is_type(phonetics, json_type_array) &&
            json_object_array_length(phonetics) > 0) {
            // grab first non-empty "text" if available
            const char *phon_text = NULL;
            int p_len = json_object_array_length(phonetics);
            for (int p = 0; p < p_len; p++) {
                struct json_object *pobj = json_object_array_get_idx(phonetics, p);
                const char *t = pobj ? get_string_field(pobj, "text") : NULL;
                if (t && *t) { phon_text = t; break; }
            }
            if (phon_text) printf("Phonetic: %s\n", phon_text);
        }

        struct json_object *meanings = NULL;
        if (!json_object_object_get_ex(entry, "meanings", &meanings) ||
            !json_object_is_type(meanings, json_type_array) ||
            json_object_array_length(meanings) <= 0) {
            printf("No meanings found.\n");
            continue;
        }

        int meanings_len = json_object_array_length(meanings);
        for (int m = 0; m < meanings_len; m++) {
            struct json_object *meaning = json_object_array_get_idx(meanings, m);
            if (!meaning || !json_object_is_type(meaning, json_type_object)) continue;

            const char *pos = get_string_field(meaning, "partOfSpeech");
            printf("\n[%d] Part of Speech: %s\n", m + 1, pos ? pos : "(unknown)");

            struct json_object *definitions = NULL;
            if (!json_object_object_get_ex(meaning, "definitions", &definitions) ||
                !json_object_is_type(definitions, json_type_array) ||
                json_object_array_length(definitions) <= 0) {
                printf("  (no definitions)\n");
                continue;
            }

            int defs_len = json_object_array_length(definitions);
            for (int d = 0; d < defs_len; d++) {
                struct json_object *def_obj = json_object_array_get_idx(definitions, d);
                print_definition_block(def_obj, d + 1);
            }
        }
    }

    json_object_put(root);
    return 0;
}

static int fetch_definition(const char *input_word, int flag_json, int flag_all) {
    if (!input_word || !*input_word) {
        fprintf(stderr, "Error: word is empty\n");
        return 1;
    }

    CURL *curl = curl_easy_init();
    if (!curl) {
        fprintf(stderr, "Error: curl_easy_init() failed\n");
        return 4;
    }

    struct MemoryStruct chunk;
    chunk.memory = malloc(1);
    chunk.size = 0;
    if (!chunk.memory) {
        fprintf(stderr, "Error: out of memory (malloc)\n");
        curl_easy_cleanup(curl);
        return 4;
    }

    char *encoded = curl_easy_escape(curl, input_word, 0);
    if (!encoded) {
        fprintf(stderr, "Error: curl_easy_escape() failed\n");
        free(chunk.memory);
        curl_easy_cleanup(curl);
        return 4;
    }

    int needed = snprintf(NULL, 0, BASE_URL, encoded);
    if (needed < 0) {
        fprintf(stderr, "Error: snprintf sizing failed\n");
        curl_free(encoded);
        free(chunk.memory);
        curl_easy_cleanup(curl);
        return 4;
    }

    char *url = malloc((size_t)needed + 1);
    if (!url) {
        fprintf(stderr, "Error: out of memory (url malloc)\n");
        curl_free(encoded);
        free(chunk.memory);
        curl_easy_cleanup(curl);
        return 4;
    }
    snprintf(url, (size_t)needed + 1, BASE_URL, encoded);

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "dictionary-cli/1.2");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    CURLcode res = curl_easy_perform(curl);

    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    int rc = 0;

    if (res != CURLE_OK) {
        fprintf(stderr, "Network Error: %s\n", curl_easy_strerror(res));
        rc = 4;
    } else if (http_code != 200) {
        // dictionaryapi.dev often returns a JSON object with title/message on 404
        if (chunk.memory && *chunk.memory) {
            struct json_object *probe = json_tokener_parse(chunk.memory);
            if (probe) {
                if (print_not_found_if_present(probe)) {
                    json_object_put(probe);
                    rc = 3;
                } else {
                    json_object_put(probe);
                    fprintf(stderr, "HTTP Error: %ld\n", http_code);
                    size_t n = strlen(chunk.memory);
                    fprintf(stderr, "Response (first 300 chars):\n%.*s\n",
                            (int)(n > 300 ? 300 : n), chunk.memory);
                    rc = 5;
                }
            } else {
                fprintf(stderr, "HTTP Error: %ld\n", http_code);
                rc = 5;
            }
        } else {
            fprintf(stderr, "HTTP Error: %ld\n", http_code);
            rc = 5;
        }
    } else {
        if (flag_json) {
            // raw JSON for scripting
            fputs(chunk.memory, stdout);
            if (chunk.memory[chunk.size ? chunk.size - 1 : 0] != '\n') putchar('\n');
            rc = 0;
        } else if (flag_all) {
            rc = parse_and_print_all(chunk.memory);
        } else {
            rc = parse_and_print_top(chunk.memory);
        }
    }

    free(url);
    curl_free(encoded);
    free(chunk.memory);
    curl_easy_cleanup(curl);
    return rc;
}

static void print_usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s [-a|--all] [-j|--json] <word>\n"
        "  -a, --all   Show all meanings and definitions\n"
        "  -j, --json  Print raw JSON (for scripting)\n"
        "Examples:\n"
        "  %s hello\n"
        "  %s -a hello\n"
        "  %s -j hello | jq\n"
        "  %s -a \"ice cream\"\n",
        prog, prog, prog, prog, prog
    );
}

int main(int argc, char *argv[]) {
    int flag_all = 0;
    int flag_json = 0;

    static struct option long_opts[] = {
        {"all",  no_argument, 0, 'a'},
        {"json", no_argument, 0, 'j'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "ajh", long_opts, NULL)) != -1) {
        switch (opt) {
            case 'a': flag_all = 1; break;
            case 'j': flag_json = 1; break;
            case 'h':
            default:
                print_usage(argv[0]);
                return (opt == 'h') ? 0 : 1;
        }
    }

    if (flag_all && flag_json) {
        fprintf(stderr, "Error: choose either --all or --json (not both)\n");
        print_usage(argv[0]);
        return 1;
    }

    if (optind >= argc) {
        print_usage(argv[0]);
        return 1;
    }

    const char *word = argv[optind];

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != 0) {
        fprintf(stderr, "Error: curl_global_init() failed\n");
        return 4;
    }

    int rc = fetch_definition(word, flag_json, flag_all);

    curl_global_cleanup();
    return rc;
}
