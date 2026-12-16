/*
 *  main.c
 *  neoaa
 *
 *  Created by Snoolie Keffaber on 2024/06/29.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <libgen.h>
#include <libNeoAppleArchive.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wstrict-prototypes"
#include <lzfse.h>
#pragma clang diagnostic pop

#if !(defined(_WIN32) || defined(WIN32))
#include <sys/types.h>
#endif

#define OPTSTR "i:o:a:p:f:hv"

struct option long_options[] = {
    {"input", required_argument, NULL, 'i'},
    {"output", required_argument, NULL, 'o'},
    {"path", required_argument, NULL, 'p'},
    {"file", required_argument, NULL, 'f'},
    {"algorithm", required_argument, NULL, 'a'},
    {"help", no_argument, NULL, 'h'},
    {NULL, 0, NULL, 0}
};

typedef enum {
    NEOAA_CMD_ARCHIVE,
    NEOAA_CMD_EXTRACT,
    NEOAA_CMD_LIST,
    NEOAA_CMD_ADD,
    NEOAA_CMD_WRAP,
    NEOAA_CMD_UNWRAP,
    NEOAA_CMD_VERSION,
    NEOAA_CMD_DECOMPRESS,
} NeoAACommand;

extern char *optarg;

static void show_help(void) {
    printf("Usage: neoaa command <options>\n\n");
    printf("Commands:\n\n");
    printf(" archive: archive the contents of a directory.\n");
    printf(" extract: extract files from an archive.\n");
    printf(" list: list the contents of an archive.\n");
    printf(" decompress: decompress an archive to RAW (no AEA support currently).\n");
    printf(" wrap: archive a singular file.\n");
    printf(" unwrap: extract a singular file from an archive.\n");
    printf(" version: display version of neoaa\n");
    printf("\n");
    printf("Options:\n\n");
    printf(" -i: path to the input file or directory.\n");
    printf(" -o: path to the output file or directory.\n");
    printf(" -a: algorithm for compression, lzfse (default), zlib, lzbitmap, lzma, lzraven, raw (no compression).\n");
    printf(" -p: specify path of file in archive to unwrap.\n");
    /* printf(" -f: path of file to add to the .aar specified in -i.\n"); */
    printf(" -h: this ;-)\n\n");
}

static void list_neo_aa_files(const char *inputPath) {
    NeoAAArchiveGeneric genericArchive = neo_aa_archive_generic_from_path(inputPath);
    if (!genericArchive) {
        fprintf(stderr,"Not enough free memory to list files\n");
        return;
    }
    NeoAAArchivePlain archive = genericArchive->raw;
    free(genericArchive);
    for (int i = 0; i < archive->itemCount; i++) {
        /*
         * We loop through all items to find the PAT field key.
         * The PAT field key will be what path the item is in the
         * archive. This also includes symlinks.
         */
        NeoAAArchiveItem item = archive->items[i];
        NeoAAHeader header = item->header;
        int index = neo_aa_header_get_field_key_index(header, NEO_AA_FIELD_C("PAT"));
        if (index == -1) {
            continue;
        }
        /* If index is not -1, then header has PAT field key */
        char *patStr = neo_aa_header_get_field_key_string(header, index);
        if (!patStr) {
            printf("Could not get PAT entry in header\n");
            continue;
        }
        printf("%s\n",patStr);
        free(patStr);
    }
    neo_aa_archive_plain_destroy_nozero(archive);
}

static void add_file_in_neo_aa(const char *inputPath, const char *outputPath, const char *addPath, int compress) {
    NeoAAHeader header = neo_aa_header_create();
    if (!header) {
        fprintf(stderr,"Failed to create header\n");
        return;
    }
    char *fileName = basename((char *)addPath);
    /* Declare our file as, well, a file */
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("TYP"), 1, 'F');
    /* Declare our PAT to be our file name */
    neo_aa_header_set_field_string(header, NEO_AA_FIELD_C("PAT"), strlen(fileName), fileName);
    /* Set other field keys */
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("UID"), 2, 0x1F5);
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("GID"), 1, 0x14);
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("MOD"), 2, 0x1ED);
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("FLG"), 1, 0);
    /* Crete the NeoAAArchiveItem item */
    NeoAAArchiveItem item = neo_aa_archive_item_create_with_header(header);
    if (!item) {
        neo_aa_header_destroy_nozero(header);
        fprintf(stderr,"Failed to create item\n");
        return;
    }
    FILE *fp = fopen(addPath, "rb");
    if (!fp) {
        neo_aa_archive_item_destroy_nozero(item);
        fprintf(stderr,"Failed to open input path\n");
        return;
    }
    if (fseeko(fp, 0, SEEK_END) != 0) {
        fprintf(stderr,"reached SEEK_END. If you see this, something is seriously wrong! Please make an issue with the archive file so I (or whoever is maintaining neoaa) can investigate.\n");
        fclose(fp);
        return;
    }
    off_t fileSize = ftello(fp);
    if (fileSize < 0 || fseeko(fp, 0, SEEK_SET) != 0) {
        fprintf(stderr,"File size is smaller. If you see this, something is seriously wrong! Please make an issue with the archive file so I (or whoever is maintaining neoaa) can investigate.\n");
        fclose(fp);
        return;
    }
    uint64_t binarySize = (uint64_t)fileSize;
    if (binarySize < 6) {
        /* Compressed or uncompressed, a .aar *cannot* be less than 6 bytes. */
        fclose(fp);
        fprintf(stderr,"AAR is less than 6 bytes \n");
        return;
    }
    /* allocate our uncompressed data */
    uint8_t *data = malloc(binarySize);
    if (!data) {
        fclose(fp);
        neo_aa_archive_item_destroy_nozero(item);
        fprintf(stderr,"Not enough memory to allocate file into memory\n");
        return;
    }
    ssize_t bytesRead = fread(data, binarySize, 1, fp);
    fclose(fp);
    if (bytesRead < binarySize) {
        neo_aa_archive_item_destroy_nozero(item);
        fprintf(stderr,"Failed to read the entire file\n");
        return;
    }
    
    /* Handle other than RAW later */
    neo_aa_header_set_field_blob(header, NEO_AA_FIELD_C("DAT"), 0, binarySize);
    neo_aa_archive_item_add_blob_data(item, (char *)data, binarySize);
    free(data);
    
    /* Make NeoAAArchivePlain from inputPath */
    NeoAAArchiveGeneric plainInputArchive = neo_aa_archive_generic_from_path(inputPath);
    if (!plainInputArchive) {
        neo_aa_archive_item_destroy_nozero(item);
        fprintf(stderr,"Not enough memory to make NeoAAArchiveGeneric\n");
        return;
    }
    NeoAAArchivePlain rawInput = plainInputArchive->raw;
    /* VLAs are ugly but eh */
    NeoAAArchiveItem itemList[rawInput->itemCount + 1];
    memcpy(itemList, rawInput->items, rawInput->itemCount * sizeof(NeoAAArchiveItem));
    itemList[rawInput->itemCount] = item;
    free(plainInputArchive);
    /*
     * NOTE: We *NEED* to use the copy variant here instead of nocopy
     * This is as with our itemList, we hold pointers to items that
     * are on the rawInput NeoAAArchivePlain. So, when we do the following
     * neo_aa_archive_plain_destroy_nozero(rawInput) call, we inadvertinely
     * make itemList VLA unsafe to use as it holds pointers that have
     * been already free'd. The regular variant of the function does the copying
     * for us, thus is safe for our use, even if it does sadly indicate slowness...
     */
    NeoAAArchivePlain archive = neo_aa_archive_plain_create_with_items(itemList, rawInput->itemCount + 1);
    neo_aa_archive_plain_destroy_nozero(rawInput);
    if (!archive) {
        fprintf(stderr,"Failed to create NeoAAArchivePlain\n");
        return;
    }
    neo_aa_archive_plain_compress_write_path(archive, compress, outputPath);
    neo_aa_archive_plain_destroy_nozero(archive);
}

static void wrap_file_in_neo_aa(const char *inputPath, const char *outputPath, int compress) {
    NeoAAHeader header = neo_aa_header_create();
    if (!header) {
        fprintf(stderr,"Failed to create header\n");
        return;
    }
    char *fileName = basename((char *)inputPath);
    /* Declare our file as, well, a file */
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("TYP"), 1, 'F');
    /* Declare our PAT to be our file name */
    neo_aa_header_set_field_string(header, NEO_AA_FIELD_C("PAT"), strlen(fileName), fileName);
    /* Set other field keys */
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("UID"), 2, 0x1F5);
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("GID"), 1, 0x14);
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("MOD"), 2, 0x1ED);
    neo_aa_header_set_field_uint(header, NEO_AA_FIELD_C("FLG"), 1, 0);
    /* Crete the NeoAAArchiveItem item */
    NeoAAArchiveItem item = neo_aa_archive_item_create_with_header(header);
    if (!item) {
        neo_aa_header_destroy_nozero(header);
        fprintf(stderr,"Failed to create item\n");
        return;
    }
    FILE *fp = fopen(inputPath, "r");
    if (!fp) {
        neo_aa_archive_item_destroy_nozero(item);
        fprintf(stderr,"Failed to open input path\n");
        return;
    }
    if (fseeko(fp, 0, SEEK_END) != 0) {
        fprintf(stderr,"reached SEEK_END. If you see this, something is seriously wrong! Please make an issue with the archive file so I (or whoever is maintaining neoaa) can investigate.\n");
        fclose(fp);
        return;
    }
    off_t fileSize = ftello(fp);
    if (fileSize < 0 || fseeko(fp, 0, SEEK_SET) != 0) {
        fprintf(stderr,"File size is smaller. If you see this, something is seriously wrong! Please make an issue with the archive file so I (or whoever is maintaining neoaa) can investigate.\n");
        fclose(fp);
        return;
    }
    uint64_t binarySize = (uint64_t)fileSize;
    if (binarySize < 6) {
        /* Compressed or uncompressed, a .aar *cannot* be less than 6 bytes. */
        fclose(fp);
        fprintf(stderr,"AAR is less than 6 bytes \n");
        return;
    }
    /* allocate our uncompressed data */
    uint8_t *data = malloc(binarySize);
    if (!data) {
        fclose(fp);
        neo_aa_archive_item_destroy_nozero(item);
        fprintf(stderr,"Not enough memory to allocate file into memory\n");
        return;
    }
    ssize_t bytesRead = fread(data, 1, binarySize, fp);
    fclose(fp);
    if (bytesRead < binarySize) {
        neo_aa_archive_item_destroy_nozero(item);
        fprintf(stderr,"Failed to read the entire file\n");
        return;
    }
    
    /* Handle other than RAW later */
    neo_aa_header_set_field_blob(header, NEO_AA_FIELD_C("DAT"), 0, binarySize);
    neo_aa_archive_item_add_blob_data(item, (char *)data, binarySize);
    free(data);
    NeoAAArchiveItem *itemList = &item;
    NeoAAArchivePlain archive = neo_aa_archive_plain_create_with_items_nocopy(itemList, 1);
    if (!archive) {
        fprintf(stderr,"Failed to create NeoAAArchivePlain\n");
        return;
    }
    neo_aa_archive_plain_compress_write_path(archive, compress, outputPath);
    neo_aa_archive_plain_destroy_nozero(archive);
}

static void unwrap_file_out_of_neo_aa(const char *inputPath, const char *outputPath, char *pathString) {
    NeoAAArchiveGeneric genericArchive = neo_aa_archive_generic_from_path(inputPath);
    if (!genericArchive) {
        fprintf(stderr,"Not enough free memory to list files\n");
        return;
    }
    NeoAAArchivePlain archive = genericArchive->raw;
    free(genericArchive);
    for (int i = 0; i < archive->itemCount; i++) {
        /*
         * We loop through all items to find the PAT field key.
         * The PAT field key will be what path the item is in the
         * archive. This also includes symlinks.
         */
        NeoAAArchiveItem item = archive->items[i];
        NeoAAHeader header = item->header;
        int index = neo_aa_header_get_field_key_index(header, NEO_AA_FIELD_C("PAT"));
        if (index == -1) {
            continue;
        }
        /* If index is not -1, then header has PAT field key */
        char *patStr = neo_aa_header_get_field_key_string(header, index);
        if (!patStr) {
            printf("Could not get PAT entry in header\n");
            continue;
        }
        if (strncmp(pathString,patStr,strlen(pathString)) == 0) {
            free(patStr);
            /* Unwrap file */
            FILE *fp = fopen(outputPath, "w");
            if (!fp) {
                fprintf(stderr,"Failed to open outputPath.\n");
                neo_aa_archive_plain_destroy_nozero(archive);
                return;
            }
            fwrite(item->encodedBlobData, item->encodedBlobDataSize, 1, fp);
            fclose(fp);
            neo_aa_archive_plain_destroy_nozero(archive);
            return;
        }
        free(patStr);
    }
    printf("Could not find file at the specified path in the project.\n");
    neo_aa_archive_plain_destroy_nozero(archive);
}

static int extract_archive_to_path(const char *inputPath, const char *outputPath) {
    if (!inputPath || !outputPath) {
        fprintf(stderr, "No input/output path.\n");
        return -1;
    }

    FILE *fp = fopen(inputPath, "rb");
    if (!fp) {
        fprintf(stderr, "Failed to open input archive.\n");
        return -1;
    }

    unsigned char magic[4];

    if (fread(magic, 1, sizeof(magic), fp) != sizeof(magic)) {
        fprintf(stderr, "Failed to read archive magic.\n");
        fclose(fp);
        return -1;
    }

    fclose(fp);

#ifndef EXCLUDE_AEA_SUPPORT
    if (memcmp(magic, "AEA1", 4) == 0) {
        if (neo_aea_extract_to_path(inputPath, outputPath, NULL, NULL, NULL, 0, NULL, 0) != 0) {
            fprintf(stderr, "Failed to extract AEA archive.\n");
            return -1;
        }

        return 0;
    }
#endif

    /* If not AEA, assume AA01 / YAA1... */
    if (neo_aa_extract_aar_to_path_err(inputPath, outputPath) != 0) {
        fprintf(stderr, "Failed to extract AAR archive.\n");
        return -1;
    }

    return 0;
}

int main(int argc, const char * argv[]) {
    if (argc < 2) {
        show_help();
        return 0;
    }
    /* Parse commands */
    NeoAACommand neoaaCommand;
    const char *commandString = argv[1];
    if (strncmp(commandString, "archive", 7) == 0) {
        neoaaCommand = NEOAA_CMD_ARCHIVE;
    } else if (strncmp(commandString, "extract", 7) == 0) {
        neoaaCommand = NEOAA_CMD_EXTRACT;
    } else if (strncmp(commandString, "list", 4) == 0) {
        neoaaCommand = NEOAA_CMD_LIST;
    } else if (strncmp(commandString, "add", 3) == 0) {
        neoaaCommand = NEOAA_CMD_ADD;
    } else if (strncmp(commandString, "wrap", 4) == 0) {
        neoaaCommand = NEOAA_CMD_WRAP;
    } else if (strncmp(commandString, "unwrap", 6) == 0) {
        neoaaCommand = NEOAA_CMD_UNWRAP;
    } else if (strncmp(commandString, "version", 7) == 0) {
        neoaaCommand = NEOAA_CMD_VERSION;
    } else if (strncmp(commandString, "-version", 8) == 0) {
        neoaaCommand = NEOAA_CMD_VERSION;
    } else if (strncmp(commandString, "--version", 9) == 0) {
        neoaaCommand = NEOAA_CMD_VERSION;
    } else if (strncmp(commandString, "decompress", 10) == 0) {
        neoaaCommand = NEOAA_CMD_DECOMPRESS;
    } else if (strncmp(commandString, "-h", 2) == 0) {
        /* If the user uses -h without a command, show help */
        show_help();
        return 0;
    } else if (strncmp(commandString, "help", 4) == 0) {
        show_help();
        return 0;
    } else if (strncmp(commandString, "--help", 6) == 0) {
        show_help();
        return 0;
    } else {
        printf("Invalid command.\n");
        show_help();
        return 0;
    }
    /* Hack to get getopt() to skip the command in argv */
    argv++;
    argc--;

    char *inputPath = NULL;
    char *outputPath = NULL;
    char *algorithmString = NULL;
    char *pathSpecifierString = NULL;
    char *fileAddString = NULL;
    int showHelp = 0;
    
    /* Parse args */
    int opt;
    while ((opt = getopt_long(argc, (char* const *)argv, OPTSTR, long_options, NULL)) != -1) {
        if (opt == 'i') {
            inputPath = optarg;
        } else if (opt == 'o') {
            outputPath = optarg;
        } else if (opt == 'a') {
            algorithmString = optarg;
        } else if (opt == 'p') {
            pathSpecifierString = optarg;
        } else if (opt == 'f') {
            fileAddString = optarg;
        } else if (opt == 'h') {
            /* Show help */
            showHelp = 1;
        }
    }
    if (showHelp) {
        if (NEOAA_CMD_ARCHIVE == neoaaCommand) {
            printf("Usage: neoaa archive --input <input> --output <output>\n\n");
            printf("Options:\n");
            printf("-i, --input <input>    path to the input directory to archive\n");
            printf("-o, --output <output>  path to the output aar\n\n");
        } else if (NEOAA_CMD_EXTRACT == neoaaCommand) {
            printf("Usage: neoaa extract --input <input> --output <output>\n\n");
            printf("Options:\n");
            printf("-i, --input <input>    path to the input aar/aea to extract\n");
#ifndef EXCLUDE_AEA_SUPPORT
            printf("-o, --output <output>  path to the output directory for aar, or output file for aea\n\n");
#else
            printf("-o, --output <output>  path to the output directory for aar\n\n");
#endif
        } else if (NEOAA_CMD_LIST == neoaaCommand) {
            printf("Usage: neoaa list --input <input>\n\n");
            printf("Options:\n");
            printf("-i, --input <input>         path to the input aar to list\n\n");
        } else if (NEOAA_CMD_ADD == neoaaCommand) {
            printf("Usage: neoaa add --input <input> --output <output> --file <file> --algorithm <algorithm>\n\n");
            printf("Options:\n");
            printf("-i, --input <input>         path to the input aar\n");
            printf("-o, --output <output>       path to the output aar\n");
            printf("-f, --file <file>           path to the file to add\n");
            printf("-a, --algorithm <algorithm> compression algorithm of aar\n\n");
        } else if (NEOAA_CMD_WRAP == neoaaCommand) {
            printf("Usage: neoaa wrap --input <input> --output <output> --algorithm <algorithm>\n\n");
            printf("Options:\n");
            printf("-i, --input <input>         path to the input file to wrap\n");
            printf("-o, --output <output>       path to the output aar\n");
            printf("-a, --algorithm <algorithm> compression algorithm of aar\n\n");
        } else if (NEOAA_CMD_UNWRAP == neoaaCommand) {
            printf("Usage: neoaa unwrap --input <input> --output <output> --path <path>\n\n");
            printf("Options:\n");
            printf("-i, --input <input>    path to the input aar to unwrap\n");
            printf("-o, --output <output>  path to the output file from the aar\n");
            printf("-p, --path <path>      path of the file in the aar to unwrap\n\n");
        } else if (NEOAA_CMD_DECOMPRESS == neoaaCommand) {
            printf("Usage: neoaa decompress --input <input> --output <output>\n\n");
            printf("Options:\n");
            printf("-i, --input <input>    path to the input aar to decompress\n");
            printf("-o, --output <output>  path to the output aar to write\n");
            printf("-a, --algorithm <alg>  (optional) for recompressing after decompress, specify the algorithm\n\n");
        } else {
            show_help();
            return 0;
        }
        return 0;
    }
    
    int compress;
    
    /* Parse algorithmString */
    if (algorithmString) {
        if (!strncmp(algorithmString, "raw", 3)) {
            compress = NEO_AA_COMPRESSION_NONE;
        } else if (!strncmp(algorithmString, "zlib", 4)) {
            compress = NEO_AA_COMPRESSION_ZLIB;
        } else if (!strncmp(algorithmString, "lzfse", 5)) {
            compress = NEO_AA_COMPRESSION_LZFSE;
        } else if (!strncmp(algorithmString, "lzbitmap", 8)) {
            compress = NEO_AA_COMPRESSION_LZBITMAP;
        } else if (!strncmp(algorithmString, "lzraven", 7)) {
            compress = NEO_AA_COMPRESSION_LZRAVEN;
        } else if (!strncmp(algorithmString, "lzma", 4)) {
            compress = NEO_AA_COMPRESSION_LZMA;
        } else if (!strncmp(algorithmString, "lz4", 3)) {
            printf("lz4 is currently not supported, using lzma instead...\n");
            compress = NEO_AA_COMPRESSION_LZMA;
        } else if (!strncmp(algorithmString, "lzvn", 4)) {
            printf("lzvn is currently not supported, using lzfse instead...\n");
            compress = NEO_AA_COMPRESSION_LZFSE;
        } else {
            /* Default compression is LZFSE */
            compress = NEO_AA_COMPRESSION_LZFSE;
        }
    } else {
        /* Default compression is LZFSE */
        compress = NEO_AA_COMPRESSION_LZFSE;
    }
    
    /* NEOAA_CMD_VERSION is the only command where inputPath is not needed */
    if (NEOAA_CMD_VERSION == neoaaCommand) {
        printf("1.0 Beta 5");
#ifdef DEBUG
        printf(" (debug)");
#endif
        printf("\n");
        return 0;
    }
    if (!inputPath) {
        printf("No -i specified.\n");
        show_help();
    }
    if (NEOAA_CMD_LIST == neoaaCommand) {
        list_neo_aa_files(inputPath);
    } else if (NEOAA_CMD_WRAP == neoaaCommand) {
        if (!outputPath) {
            printf("No -o specified.\n");
            return 0;
        }
        wrap_file_in_neo_aa(inputPath, outputPath, compress);
    } else if (NEOAA_CMD_UNWRAP == neoaaCommand) {
        if (!outputPath) {
            printf("No -o specified.\n");
            return 0;
        }
        if (!pathSpecifierString) {
            printf("No -p specified.\n");
            return 0;
        }
        unwrap_file_out_of_neo_aa(inputPath, outputPath, pathSpecifierString);
    } else if (NEOAA_CMD_ADD == neoaaCommand) {
        if (!outputPath) {
            printf("No -o specified.\n");
            return 0;
        }
        if (!fileAddString) {
            printf("No -f specified.\n");
            return 0;
        }
        add_file_in_neo_aa(inputPath, outputPath, fileAddString, compress);
    } else if (NEOAA_CMD_EXTRACT == neoaaCommand) {
        if (!outputPath) {
            printf("No -o specified.\n");
            return 0;
        }
        extract_archive_to_path(inputPath, outputPath);
    } else if (NEOAA_CMD_ARCHIVE == neoaaCommand) {
        if (!outputPath) {
            printf("No -o specified.\n");
            return 0;
        }
        NeoArchivePlain archive = neo_aa_archive_plain_from_directory(inputPath);
        if (!archive) {
            fprintf(stderr, "Failed to create archive from items\n");
            return -1;
        }

        /* Write the archive */
        neo_aa_archive_plain_compress_write_path(archive, compress, outputPath);
        neo_aa_archive_plain_destroy_nozero(archive);
    } else if (NEOAA_CMD_DECOMPRESS == neoaaCommand) {
        if (!outputPath) {
            printf("No -o specified.\n");
            return 0;
        }
        NeoArchiveGeneric generic = neo_aa_archive_generic_from_path(inputPath);
        if (generic && generic->raw) {
            NeoArchivePlain plain = generic->raw;
            if (algorithmString && generic->compression == compress) {
                printf("Warning: Recompressing to the same compression format the archive already is (-a with decompress specifies what to recompress to later if wanted, not what the original archive was!)\n");
            }
            free(generic);
            if (algorithmString) {
                neo_aa_archive_plain_compress_write_path(plain, compress, outputPath);
            } else {
                neo_aa_archive_plain_write_path(plain, outputPath);
            }
            neo_aa_archive_plain_destroy(plain);
        } else {
            printf("Failed to decompress archive.\n");
        }
    }
    return 0;
}
