#include "source.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#endif

FILE *source_open_file(const char *path, bool writing)
{
#ifdef _WIN32
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    if (length == 0)
        return NULL;
    wchar_t *wide = malloc((size_t)length * sizeof(*wide));
    if (wide == NULL)
        return NULL;
    FILE *file = NULL;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, length) != 0)
        file = _wfopen(wide, writing ? L"wb" : L"rb");
    free(wide);
    return file;
#else
    return fopen(path, writing ? "wb" : "rb");
#endif
}

SourceResult source_load(const char *path, SourceBuffer *out) {
    if (path == NULL ||out == NULL)
        return SOURCE_ERR_OPEN;

    out -> data = NULL;
    out -> length = 0;

    FILE *file = source_open_file(path, false);
    if (file == NULL)
        return SOURCE_ERR_OPEN;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return SOURCE_ERR_SEEK;
    }

    long file_size = ftell(file);
    if(file_size < 0) {
        fclose(file);
        return SOURCE_ERR_TELL;
    }

    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return SOURCE_ERR_SEEK;
    }

    size_t length = (size_t)file_size;
    /* +1 for the terminator; ftell fits in long, so it cannot wrap size_t. */
    char *data = (char*)malloc(length + 1);
    if (data == NULL) {
        fclose(file);
        return SOURCE_ERR_ALLOC;
    }

    size_t bytes_read = fread(data, 1, length, file);
    fclose(file);
    if (bytes_read != length) {
        free(data);
        return SOURCE_ERR_READ;
    }

    data[length] = '\0';
    out->data = data;
    out->length = length;
    return SOURCE_OK;
}

void source_free(SourceBuffer *source) {
    if (source == NULL)
        return;

    free(source->data);

    source->data = NULL;
    source->length = 0;
}
