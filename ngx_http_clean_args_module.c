#include <nginx.h>
#include <ngx_config.h>
#include <ngx_core.h>
#include <ngx_http.h>


ngx_int_t ngx_http_clean_args_pre_config(ngx_conf_t *cf);
void *ngx_http_clean_args_create_loc_conf(ngx_conf_t *cf);
char *ngx_http_clean_args_merge_loc_conf(ngx_conf_t *cf, void *parent, void *child);
char *ngx_conf_set_filter_patterns(ngx_conf_t *cf, ngx_command_t *cmd, void *conf);
ngx_int_t ngx_http_clean_args_variable(ngx_http_request_t *r, ngx_http_variable_value_t *v, uintptr_t data);
ngx_int_t ngx_http_clean_args_cmp(const ngx_queue_t *one, const ngx_queue_t *two);
ngx_int_t ngx_http_clean_args_wildcmp(ngx_str_t *str, ngx_str_t *pattern);

typedef struct {
    ngx_flag_t   sort;
    ngx_array_t *filter_patterns;
} ngx_http_clean_args_loc_conf_t;

typedef struct {
    ngx_queue_t queue;
    ngx_str_t key;
    ngx_str_t complete;
} ngx_http_clean_args_param_t;


static ngx_http_variable_t ngx_http_clean_args_vars[] = {
    { ngx_string("clean_args"),
      NULL,
      ngx_http_clean_args_variable,
      0, 0 /*NGX_HTTP_VAR_NOCACHEABLE*/, 0 },

    { ngx_null_string, NULL, NULL, 0, 0, 0 }
};


static ngx_command_t ngx_http_clean_args_commands[] = {
    { ngx_string("clean_args_sort"),
      NGX_HTTP_MAIN_CONF|NGX_HTTP_SRV_CONF|NGX_HTTP_LOC_CONF|NGX_CONF_FLAG,
      ngx_conf_set_flag_slot,
      NGX_HTTP_LOC_CONF_OFFSET,
      offsetof(ngx_http_clean_args_loc_conf_t, sort),
      NULL },

    { ngx_string("clean_args_filter"),
      NGX_HTTP_MAIN_CONF|NGX_HTTP_SRV_CONF|NGX_HTTP_LOC_CONF|NGX_CONF_1MORE,
      ngx_conf_set_filter_patterns,
      NGX_HTTP_LOC_CONF_OFFSET,
      offsetof(ngx_http_clean_args_loc_conf_t, filter_patterns),
      NULL },

    ngx_null_command
};


static ngx_http_module_t ngx_http_clean_args_module_ctx = {
    ngx_http_clean_args_pre_config,         /* preconfiguration */
    NULL,                                   /* postconfiguration */

    NULL,                                   /* create main configuration */
    NULL,                                   /* init main configuration */

    NULL,                                   /* create server configuration */
    NULL,                                   /* merge server configuration */

    ngx_http_clean_args_create_loc_conf,    /* create location configuration */
    ngx_http_clean_args_merge_loc_conf      /* merge location configuration */
};


ngx_module_t ngx_http_clean_args_module = {
    NGX_MODULE_V1,
    &ngx_http_clean_args_module_ctx,    /* module context */
    ngx_http_clean_args_commands,       /* module directives */
    NGX_HTTP_MODULE,                    /* module type */
    NULL,                               /* init master */
    NULL,                               /* init module */
    NULL,                               /* init process */
    NULL,                               /* init thread */
    NULL,                               /* exit thread */
    NULL,                               /* exit process */
    NULL,                               /* exit master */
    NGX_MODULE_V1_PADDING
};


ngx_int_t
ngx_http_clean_args_pre_config(ngx_conf_t *cf)
{
    ngx_http_variable_t  *var, *v;

    for (v = ngx_http_clean_args_vars; v->name.len; v++) {
        var = ngx_http_add_variable(cf, &v->name, v->flags);
        if (var == NULL) {
            ngx_log_error(NGX_LOG_ERR, cf->log, 0, "Can not add '%V' variable handler", &v->name);
            return NGX_ERROR;
        }

        var->get_handler = v->get_handler;
        var->data = v->data;
    }

    return NGX_OK;
}

void *
ngx_http_clean_args_create_loc_conf(ngx_conf_t *cf)
{
    ngx_http_clean_args_loc_conf_t *conf;

    conf = ngx_pcalloc(cf->pool, sizeof(ngx_http_clean_args_loc_conf_t));
    if (conf == NULL) {
        return NULL;
    }

    conf->sort = NGX_CONF_UNSET;
    conf->filter_patterns = NGX_CONF_UNSET_PTR;

    return conf;
}

char *
ngx_http_clean_args_merge_loc_conf(ngx_conf_t *cf, void *parent, void *child)
{
    ngx_http_clean_args_loc_conf_t *prev = parent;
    ngx_http_clean_args_loc_conf_t *conf = child;

    ngx_conf_merge_value(conf->sort, prev->sort, 1);
    ngx_conf_merge_ptr_value(conf->filter_patterns, prev->filter_patterns, NULL);

    return NGX_CONF_OK;
}

char *
ngx_conf_set_filter_patterns(ngx_conf_t *cf, ngx_command_t *cmd, void *conf)
{
    char  *p = conf;

    ngx_array_t     **field;
    ngx_str_t        *value, *s;
    ngx_uint_t        i, j;
    ngx_flag_t        exists;

    field = (ngx_array_t **) (p + cmd->offset);

    if (*field != NGX_CONF_UNSET_PTR) {
        return "is duplicate";
    }

    *field = ngx_array_create(cf->pool, cf->args->nelts, sizeof(ngx_str_t));
    if (*field == NULL) {
        return NGX_CONF_ERROR;
    }

    value = cf->args->elts;

    for (i = 1; i < cf->args->nelts; i++) {
        // pattern: +wildcard or -wildcard
        if (!(value[i].len > 1 &&
                (value[i].data[0] == '+' || value[i].data[0] == '-'))) {
            ngx_log_error(NGX_LOG_WARN, cf->log, 0, "Wrong pattern '%V': should start + or - sign", &value[i]);
            continue;
        }

        exists = 0;
        s = (*field)->elts;
        for (j = 0; j < (*field)->nelts; j++) {
            if ((value[i].len == s[j].len) && ngx_strncasecmp(value[i].data, s[j].data, value[i].len) == 0) {
                exists = 1;
                ngx_log_debug1(NGX_LOG_DEBUG, cf->log, 0, "Skip dublicate '%V' pattern", &value[i]);
                break;
            }
        }

        if (!exists) {
            s = ngx_array_push(*field);
            if (s == NULL) {
                return NGX_CONF_ERROR;
            }

            *s = value[i];
        }
    }

    return NGX_CONF_OK;
}

ngx_int_t
ngx_http_clean_args_variable(ngx_http_request_t *r, ngx_http_variable_value_t *var, uintptr_t data)
{
    ngx_http_clean_args_loc_conf_t  *sqlc = ngx_http_get_module_loc_conf(r, ngx_http_clean_args_module);
    ngx_http_clean_args_param_t     *param;
    u_char                          *p, *amp, *equal, *last, sign;
    ngx_queue_t                     *q, args_queue;
    ngx_flag_t                       pass;
    ngx_str_t                       *value, wildcard;
    ngx_uint_t                       i;

    if (r->args.len == 0) {
        var->len = 0;
        var->data = (u_char*) "";
        return NGX_OK;
    }

    if (var->len > 0) {
        return NGX_OK;
    }

    // fast path in cases
    // * one parameter
    // * no sort and no filter  
    if (r->args.len == 1 ||
            !(sqlc->filter_patterns || sqlc->sort)) {
        var->data = ngx_pcalloc(r->pool, r->args.len);
        if (var->data == NULL) {
            return NGX_ERROR;
        }
        var->len = r->args.len;
        ngx_memcpy(var->data, r->args.data, var->len);
        return NGX_OK;
    }

    // get args to queue
    ngx_queue_init(&args_queue);

    p = r->args.data;
    last = p + r->args.len;

    for ( /* void */ ; p < last; p++) {
        param = ngx_pcalloc(r->pool, sizeof(ngx_http_clean_args_param_t));
        if (param == NULL) {
            return NGX_ERROR;
        }

        amp = ngx_strlchr(p, last, '&');
        if (amp == NULL) {
            amp = last;
        }

        equal = ngx_strlchr(p, last, '=');
        if ((equal == NULL) || (equal > amp)) {
            equal = amp;
        }

        param->key.data = p;
        param->key.len = equal - p;

        param->complete.data = p;
        param->complete.len = amp - p;

        ngx_queue_insert_tail(&args_queue, &param->queue);

        p = amp;
    }

    // sort args queue if required
    if (sqlc->sort) {
        ngx_queue_sort(&args_queue, ngx_http_clean_args_cmp);
    }

    // make resulting clean_args
    var->data = ngx_pcalloc(r->pool, r->args.len + 2); // 1 char for extra amp and 1 for the \0
    if (var->data == NULL) {
        return NGX_ERROR;
    }

    p = var->data;
    for (q = ngx_queue_head(&args_queue); q != ngx_queue_sentinel(&args_queue); q = ngx_queue_next(q)) {
        param = ngx_queue_data(q, ngx_http_clean_args_param_t, queue);

        pass = 1; // default pass, if there is no explicit match, as if +* where added at the end
        if (sqlc->filter_patterns && (param->key.len > 0)) {
            value = sqlc->filter_patterns->elts;
            for (i = 0; i < sqlc->filter_patterns->nelts; i++) {
                // assume already checked: value is +wildcard or -wildcard
                sign = value[i].data[0]; // '+' or '-'
                wildcard.data = value[i].data + 1;
                wildcard.len = value[i].len - 1;
                //
                if (ngx_http_clean_args_wildcmp(&param->key, &wildcard) == NGX_OK) {
                    if (sign == '+') {
                        pass = 1;
                        break;
                    }
                    if (sign == '-') {
                        pass = 0;
                        break;
                    }
                }
            }
        }

        if (pass) {
            p = ngx_sprintf(p, "%V&", &param->complete);
        }
    }

    var->len = (p > var->data) ? p - var->data - 1 : 0;

    return NGX_OK;
}

static ngx_int_t
ngx_str_compare(const ngx_str_t *one, const ngx_str_t *two)
{
    ngx_int_t rc;

    rc = ngx_strncmp(one->data, two->data, ngx_min(one->len, two->len));
    if (rc == 0) {
        if (one->len < two->len) {
            rc = -1;
        } else if (one->len > two->len) {
            rc = 1;
        }
    }

    return rc;
}

ngx_int_t
ngx_http_clean_args_cmp(const ngx_queue_t *one, const ngx_queue_t *two)
{
    ngx_http_clean_args_param_t *first, *second;
    ngx_int_t rc;

    first  = ngx_queue_data(one, ngx_http_clean_args_param_t, queue);
    second = ngx_queue_data(two, ngx_http_clean_args_param_t, queue);

    rc = ngx_str_compare(&first->key, &second->key);
    if (rc == 0) {
        rc = ngx_str_compare(&first->complete, &second->complete);
    }

    return rc;
}

ngx_int_t
ngx_http_clean_args_wildcmp(ngx_str_t *str, ngx_str_t *pattern)
{
    u_char *s = str->data;
    u_char *s_end = str->data + str->len;
    u_char *p = pattern->data;
    u_char *p_end = pattern->data + pattern->len;
    u_char *star = NULL;
    u_char *ss = s;

    while (s < s_end) {
        if (p < p_end && *p == '*') {
            star = p++;
            ss = s;
        } else if (p < p_end && (*p == *s || *p == '?')) {
            p++;
            s++;
        } else if (star) {
            p = star + 1;
            s = ++ss;
        } else {
            return NGX_ERROR; // No match
        }
    }

    while (p < p_end && *p == '*') {
        p++;
    }

    return (p == p_end) ? NGX_OK : NGX_ERROR;
}
