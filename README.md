# Nginx Clean Args Module

This Nginx module filters and sorts the query string parameters of an HTTP request lexicographically and provide the `$clean_args` variable.

This is especially useful for caching issues, for example with the `proxy_cache_key` directive.

Requests like `/uri?b=2&a=1&c=3`, `/uri?b=2&c=3&a=1`, `/uri?c=3&a=1&b=2` will produce the same variable equal to `a=1&b=2&c=3`.

It is also possible to filter query parameters by defining the rsync-like rule in `clean_args_filter` directive. 


## Configuration

### Variables

**$clean_args** - A variable that contains the sorted and filtered query string parameters.

### Directives

#### clean_args_sort

```
Syntax:  clean_args_sort on | off;
Default: clean_args_sort on;
Context: http, server, location
```

Enables or disables sorting of the query string parameters (by whole key=value).

#### clean_args_filter

```
Syntax:  clean_args_filter (+|-)PATTERN[ (+|-)PATTERN];
Default: clean_args_filter +*;
Context: http, server, location
```

Parameters are checked against `+include` and `-exclude` patterns. The first matching pattern decides whether to include or exclude the parameter. If no suitable pattern is found at the end, the parameter will be included, as if there was `+*` at the end.

Example:

```
# Allow only id and user, deny everything else
clean_args_filter +id +user -*;

# Or: deny password and token, allow everything else. Assume implicit +* at the end
clean_args_filter -password -token;

# Complex case: deny all foo* except foobar
clean_args_filter +foobar -foo*;

# Clean out analytic's parameters
clean_args_filter -utm_* -_openstat -?clid -??clid;
```

### Example

```
pid         logs/nginx.pid;
error_log   logs/nginx-main_error.log debug;

# Development Mode
master_process      off;
daemon              off;
worker_processes    2;

events {
  worker_connections  1024;
  #use                 kqueue; # MacOS
  use                 epoll; # Linux
}

http {
  default_type    text/plain;

  types {
      text/html   html;
  }

  log_format main '$remote_addr [$time_local] $host "$request" $request_time '
                  '$status $body_bytes_sent "$http_referer" "$http_user_agent" '
                  'cache_status: "$upstream_cache_status" args: "$args clean_args: "$clean_args"';

  access_log       logs/nginx-http_access.log;

  proxy_cache_path /tmp/cache levels=1:2 keys_zone=zone:10m inactive=10d max_size=100m;

  server {
    listen          8080;
    server_name     localhost;

    access_log       logs/nginx-http_access.log main;

    clean_args_sort on;

    location /filtered {
      clean_args_filters -_ -utm_* +*;

      proxy_set_header Host "static_files_server";
      proxy_pass http://localhost:8081;

      proxy_cache zone;
      proxy_cache_key "$clean_args";
      proxy_cache_valid 200 1m;
    }

    location / {
      proxy_pass http://localhost:8081;

      proxy_cache zone;
      proxy_cache_key "$clean_args";
      proxy_cache_valid 200 10m;
    }
  }

  server {
    listen          8081;

    location / {
      return 200 "$args\n";
    }
  }
}
```

## Installation Instructions

[Download Nginx](http://nginx.org/en/download.html) source and uncompress it. Then run ./configure with --add-module as usual:

```
$ ./configure \
    ...
    --add-module=../ngx_http_clean_args_module \
    ...
$ make
```
