/* A Bison parser, made by GNU Bison 3.8.2.  */

/* Bison interface for Yacc-like parsers in C

   Copyright (C) 1984, 1989-1990, 2000-2015, 2018-2021 Free Software Foundation,
   Inc.

   This program is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <https://www.gnu.org/licenses/>.  */

/* As a special exception, you may create a larger work that contains
   part or all of the Bison parser skeleton and distribute that work
   under terms of your choice, so long as that work isn't itself a
   parser generator using the skeleton or a modified version thereof
   as a parser skeleton.  Alternatively, if you modify or redistribute
   the parser skeleton itself, you may (at your option) remove this
   special exception, which will cause the skeleton and the resulting
   Bison output files to be licensed under the GNU General Public
   License without this special exception.

   This special exception was added by the Free Software Foundation in
   version 2.2 of Bison.  */

/* DO NOT RELY ON FEATURES THAT ARE NOT DOCUMENTED in the manual,
   especially those whose name start with YY_ or yy_.  They are
   private implementation details that can be changed or removed.  */

#ifndef YY_SEMANAGE_CONF_PARSE_H_INCLUDED
# define YY_SEMANAGE_CONF_PARSE_H_INCLUDED
/* Debug traces.  */
#ifndef SEMANAGE_DEBUG
# if defined YYDEBUG
#if YYDEBUG
#   define SEMANAGE_DEBUG 1
#  else
#   define SEMANAGE_DEBUG 0
#  endif
# else /* ! defined YYDEBUG */
#  define SEMANAGE_DEBUG 0
# endif /* ! defined YYDEBUG */
#endif  /* ! defined SEMANAGE_DEBUG */
#if SEMANAGE_DEBUG
extern int semanage_debug;
#endif

/* Token kinds.  */
#ifndef SEMANAGE_TOKENTYPE
# define SEMANAGE_TOKENTYPE
  enum semanage_tokentype
  {
    SEMANAGE_EMPTY = -2,
    SEMANAGE_EOF = 0,              /* "end of file"  */
    SEMANAGE_error = 256,          /* error  */
    SEMANAGE_UNDEF = 257,          /* "invalid token"  */
    MODULE_STORE = 258,            /* MODULE_STORE  */
    VERSION = 259,                 /* VERSION  */
    EXPAND_CHECK = 260,            /* EXPAND_CHECK  */
    FILE_MODE = 261,               /* FILE_MODE  */
    SAVE_PREVIOUS = 262,           /* SAVE_PREVIOUS  */
    SAVE_LINKED = 263,             /* SAVE_LINKED  */
    TARGET_PLATFORM = 264,         /* TARGET_PLATFORM  */
    COMPILER_DIR = 265,            /* COMPILER_DIR  */
    IGNORE_MODULE_CACHE = 266,     /* IGNORE_MODULE_CACHE  */
    STORE_ROOT = 267,              /* STORE_ROOT  */
    OPTIMIZE_POLICY = 268,         /* OPTIMIZE_POLICY  */
    MULTIPLE_DECLS = 269,          /* MULTIPLE_DECLS  */
    LOAD_POLICY_START = 270,       /* LOAD_POLICY_START  */
    SETFILES_START = 271,          /* SETFILES_START  */
    SEFCONTEXT_COMPILE_START = 272, /* SEFCONTEXT_COMPILE_START  */
    DISABLE_GENHOMEDIRCON = 273,   /* DISABLE_GENHOMEDIRCON  */
    HANDLE_UNKNOWN = 274,          /* HANDLE_UNKNOWN  */
    USEPASSWD = 275,               /* USEPASSWD  */
    IGNOREDIRS = 276,              /* IGNOREDIRS  */
    BZIP_BLOCKSIZE = 277,          /* BZIP_BLOCKSIZE  */
    BZIP_SMALL = 278,              /* BZIP_SMALL  */
    RELABEL_STORE = 279,           /* RELABEL_STORE  */
    REMOVE_HLL = 280,              /* REMOVE_HLL  */
    VERIFY_MOD_START = 281,        /* VERIFY_MOD_START  */
    VERIFY_LINKED_START = 282,     /* VERIFY_LINKED_START  */
    VERIFY_KERNEL_START = 283,     /* VERIFY_KERNEL_START  */
    BLOCK_END = 284,               /* BLOCK_END  */
    PROG_PATH = 285,               /* PROG_PATH  */
    PROG_ARGS = 286,               /* PROG_ARGS  */
    ARG = 287                      /* ARG  */
  };
  typedef enum semanage_tokentype semanage_token_kind_t;
#endif

/* Value type.  */
#if ! defined SEMANAGE_STYPE && ! defined SEMANAGE_STYPE_IS_DECLARED
union SEMANAGE_STYPE
{
#line 59 "conf-parse.y"

        int d;
        char *s;

#line 109 "conf-parse.h"

};
typedef union SEMANAGE_STYPE SEMANAGE_STYPE;
# define SEMANAGE_STYPE_IS_TRIVIAL 1
# define SEMANAGE_STYPE_IS_DECLARED 1
#endif


extern SEMANAGE_STYPE semanage_lval;


int semanage_parse (void);


#endif /* !YY_SEMANAGE_CONF_PARSE_H_INCLUDED  */
