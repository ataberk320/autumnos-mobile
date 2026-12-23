
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cJSON.h>
#include "../include/SymbolTable/table.h"
#include "../libwhike/astring.h"

char *AutumnAPI_JSONCreateRequest(const char *ep, const char *act, int id) {
    if (ep == NULL || act == NULL)
        return NULL;

    cJSON *root = cJSON_CreateObject();
    if (root == NULL)
        return NULL;

    cJSON_AddStringToObject(root, "endpoint", ep);
    cJSON_AddStringToObject(root, "action", act);
    cJSON_AddNumberToObject(root, "id", id);

    char *json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    return json_str;
}

int AutumnAPI_JSONParseResp(const char *str, char *out_stat, int max_len) 
{
    if (str == NULL || out_stat == NULL || max_len <= 0)
        return -1;

    out_stat[0] = '\0';

    cJSON *root = cJSON_Parse(str);
    if (root == NULL) {
        snprintf(out_stat, (size_t)max_len, "INVALID_JSON");
        return -1;
    }

    cJSON *status =
        cJSON_GetObjectItemCaseSensitive(root, "status");

    cJSON *code =
        cJSON_GetObjectItemCaseSensitive(root, "code");

    if (cJSON_IsString(status) && status->valuestring != NULL) {
        snprintf(out_stat, (size_t)max_len, "%s",
                 status->valuestring);
    } else {
        snprintf(out_stat, (size_t)max_len, "UNKNOWN");
    }

    int result_code =
        cJSON_IsNumber(code) ? code->valueint : -1;

    cJSON_Delete(root);
    return result_code;
}

int AutumnAPI_JSONGetString(const void *raw_object, const char *key, char *destination, size_t capacity, int required) {
	const cJSON *item;
        const cJSON *object = (const cJSON *)raw_object;
	if (!object || !key || !destination || capacity == 0)
        	return 0;

    	destination[0] = '\0';


	item = cJSON_GetObjectItemCaseSensitive(object, key);
	
	if (!item) {
		return required ? 0 : 1;
	}

	if (!cJSON_IsString(item) || !item->valuestring) return 0;
	
	return astring_copy(destination, capacity, item->valuestring);
}

int AutumnAPI_JSONGetStringOpt(const void *object, const char *key, char *destination, size_t capacity) {
	return AutumnAPI_JSONGetString(object, key, destination, capacity, 0);
}

void api_init(SYM_TAB* target_symb) {
    static JSON_API json_api = {
        .CreateRequest = AutumnAPI_JSONCreateRequest,
        .ParseResp = AutumnAPI_JSONParseResp,
	.GetString = AutumnAPI_JSONGetString,
	.GetOptionalString = AutumnAPI_JSONGetStringOpt
    };

    if (target_symb) {
        target_symb->json = &json_api;
    }
}


