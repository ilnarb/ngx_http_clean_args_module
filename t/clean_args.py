#!/usr/bin/env python3
"""
Test script for ngx_http_clean_args_module

This script provides functions for testing HTTP server with clean_args module,
allowing to call URLs and check expected response results.
"""

import sys
import json
import urllib.request
import urllib.error
import traceback
from typing import Tuple, Dict, Optional, Union


# Settings
VERBOSE = False
DEFAULT_HOST = "localhost"
DEFAULT_PORT = 8080


class CleanArgsTestResult:
    """Class for storing test results"""
    
    def __init__(self, status_code: int, body: str, headers: Dict[str, str], 
                 success: bool = True, error: str = None):
        self.status_code = status_code
        self.body = body
        self.headers = headers
        self.success = success
        self.error = error
    
    def __str__(self):
        if self.success:
            return f"SUCCESS: {self.status_code} - {self.body[:50]}..."
        else:
            return f"FAILED: {self.error}"


class CleanArgsTester:
    """Main class for testing clean_args module"""
    
    def __init__(self, host: str = DEFAULT_HOST, port: int = DEFAULT_PORT, verbose: bool = False):
        self.host = host
        self.port = port
        self.verbose = verbose
        self.base_url = f"http://{host}:{port}"
    
    def _make_request(self, method: str, path: str, headers: Dict[str, str] = None, 
                     data: bytes = None) -> CleanArgsTestResult:
        """Executes HTTP request to server"""
        url = f"{self.base_url}{path}"
        
        try:
            if self.verbose:
                print(f"Request: {method} {url}")
                if headers:
                    print(f"Headers: {headers}")
                if data:
                    print(f"Data: {data}")
            
            req = urllib.request.Request(url)
            req.get_method = lambda: method.upper()
            
            if headers:
                for key, value in headers.items():
                    req.add_header(key, value)
            
            resp = urllib.request.urlopen(req, data)
            body = resp.read().decode('utf-8', errors='ignore')
            headers_dict = dict(resp.info().items())
            
            return CleanArgsTestResult(resp.getcode(), body, headers_dict)
            
        except urllib.error.HTTPError as e:
            try:
                body = e.read().decode('utf-8', errors='ignore')
            except:
                body = ""
            
            return CleanArgsTestResult(
                e.code, body, {}, 
                success=False, 
                error=f"HTTP {e.code}: {e.reason}"
            )
        except Exception as e:
            return CleanArgsTestResult(
                0, "", {}, 
                success=False, 
                error=f"Request failed: {str(e)}"
            )
    
    def get(self, path: str, headers: Dict[str, str] = None) -> CleanArgsTestResult:
        """Executes GET request"""
        return self._make_request("GET", path, headers)
    
    def post(self, path: str, headers: Dict[str, str] = None, data: bytes = None) -> CleanArgsTestResult:
        """Executes POST request"""
        return self._make_request("POST", path, headers, data)
    
    def test_clean_args(self, url: str, expected_status: int = 200, 
                       expected_body_contains: str = None, 
                       expected_body_equals: str = None,
                       expected_headers: Dict[str, str] = None,
                       expected_clean_args: str = None) -> bool:
        """
        Tests URL with expected result verification
        
        Args:
            url: URL to test (e.g., "/test?param1=value1&param2=value2")
            expected_status: Expected HTTP status code
            expected_body_contains: String that should be contained in response body
            expected_body_equals: Exact match of response body
            expected_headers: Expected response headers
            expected_clean_args: Expected value of clean_args variable
        
        Returns:
            bool: True if test passed successfully, otherwise False
        """
        if self.verbose:
            print(f"\n=== Testing: {url} ===")
        
        result = self.get(url)
        
        # Status code check
        if result.status_code != expected_status:
            print(f"FAILED: Status code mismatch. Expected: {expected_status}, Got: {result.status_code}")
            if self.verbose:
                print(f"Response body: {result.body}")
            return False
        
        # Response body check (exact match)
        if expected_body_equals is not None:
            if result.body != expected_body_equals:
                print(f"FAILED: Body mismatch. Expected: '{expected_body_equals}', Got: '{result.body}'")
                return False
        
        # Response body check (contains)
        if expected_body_contains is not None:
            if expected_body_contains not in result.body:
                print(f"FAILED: Body should contain '{expected_body_contains}', but got: '{result.body}'")
                return False
        
        # Headers check
        if expected_headers:
            for header_name, expected_value in expected_headers.items():
                actual_value = result.headers.get(header_name)
                if actual_value != expected_value:
                    print(f"FAILED: Header '{header_name}' mismatch. Expected: '{expected_value}', Got: '{actual_value}'")
                    return False
        
        # Clean_args variable check (if present in response)
        if expected_clean_args is not None:
            # Look for clean_args in response body
            if f"clean_args:{expected_clean_args}" not in result.body:
                print(f"FAILED: clean_args variable mismatch. Expected: '{expected_clean_args}'")
                if self.verbose:
                    print(f"Response body: {result.body}")
                return False
        
        if self.verbose:
            print(f"PASSED: {url}")
            if result.body:
                print(f"Response: {result.body}")
        
        return True
    
    def run_test_suite(self) -> Dict[str, bool]:
        """
        Runs test suite for clean_args module
        
        Returns:
            Dict[str, bool]: Test results
        """
        results = {}
        
        # Basic functionality without parameters
        results["test_no_args"] = self.test_clean_args(
            "/filter",
            expected_status=200,
            expected_body_contains="clean_args:#"
        )
        
        # Single parameter
        results["test_single_arg"] = self.test_clean_args(
            "/filter?a=1",
            expected_status=200,
            expected_body_contains="clean_args:a=1#"
        )
        
        # Multiple parameters
        results["test_multiple_args"] = self.test_clean_args(
            "/filter?a=1&b=2&c=c3",
            expected_status=200,
            expected_body_contains="clean_args:a=1&b=2&c=c3#"
        )

        # Multiple parameters - sorting
        results["test_sorting1"] = self.test_clean_args(
            "/filter?c=c3&b=2&a=1",
            expected_status=200,
            expected_body_contains="clean_args:a=1&b=2&c=c3#"
        )
        results["test_sorting2"] = self.test_clean_args(
            "/filter?a1=1&aa=1&a=1",
            expected_status=200,
            expected_body_contains="clean_args:a=1&a1=1&aa=1#"
        )

        # Parameters with filtering
        results["test_filtered_args"] = self.test_clean_args(
            "/filter?c=c3&b=2&a=1&_=filtered",
            expected_status=200,
            expected_body_contains="clean_args:a=1&b=2&c=c3#"
        )
        
        # Empty values
        results["test_empty_values"] = self.test_clean_args(
            "/filter?param1=&param2=value2",
            expected_status=200,
            expected_body_contains="clean_args:param1=&param2=value2#"
        )
        
        # Special characters
        results["test_special_chars"] = self.test_clean_args(
            "/filter?param1=value%20with%20spaces&param2=value%26with%26ampersand",
            expected_status=200
        )
        
        # Duplicate parameters
        results["test_duplicate_params1"] = self.test_clean_args(
            "/sort?c=3&a=1&b=2&a=11&a=111",
            expected_status=200,
            expected_body_contains="clean_args:a=1&a=11&a=111&b=2&c=3#"
        )
        results["test_duplicate_params2"] = self.test_clean_args(
            "/sort?c=3&a=1&b=2&a=111&a=11",
            expected_status=200,
            expected_body_contains="clean_args:a=1&a=11&a=111&b=2&c=3#"
        )
        results["test_duplicate_params3"] = self.test_clean_args(
            "/sort?c=3&a=111&a=1&b=2&a=11",
            expected_status=200,
            expected_body_contains="clean_args:a=1&a=11&a=111&b=2&c=3#"
        )

        # No sorting
        results["test_nosort"] = self.test_clean_args(
            "/nosort?c=3&a=1&b=2&a=111&a=11",
            expected_status=200,
            expected_body_contains="clean_args:c=3&a=1&b=2&a=111&a=11#"
        )

        # Caching tests
        results["test_caching1"] = self.test_clean_args(
            "/cache?c=3&a=1&b=2&a=111&a=11&_=filtered",
            expected_status=200,
            expected_body_equals="c=3&a=1&b=2&a=111&a=11&_=filtered"
        )
        results["test_caching2"] = self.test_clean_args(
            "/cache?a=1&c=3&b=2&a=111&a=11&utm_source=filtered",
            expected_status=200,
            expected_body_equals="c=3&a=1&b=2&a=111&a=11&_=filtered"
        )
        results["test_caching3"] = self.test_clean_args(
            "/cache?a=1&b=2&c=3&a=11&a=111",
            expected_status=200,
            expected_body_equals="c=3&a=1&b=2&a=111&a=11&_=filtered"
        )

        return results


def main():
    """Main function for running tests"""
    import argparse
    
    parser = argparse.ArgumentParser(description="Test clean_args nginx module")
    parser.add_argument("--host", default=DEFAULT_HOST, help="Host to test (default: localhost)")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="Port to test (default: 8080)")
    parser.add_argument("--verbose", "-v", action="store_true", help="Verbose output")
    parser.add_argument("--url", help="Test specific URL instead of running test suite")
    parser.add_argument("--expected-status", type=int, default=200, help="Expected status code for specific URL test")
    
    args = parser.parse_args()
    
    tester = CleanArgsTester(args.host, args.port, args.verbose)
    
    if args.url:
        # Test specific URL
        success = tester.test_clean_args(args.url, expected_status=args.expected_status)
        sys.exit(0 if success else 1)
    else:
        # Run test suite
        print(f"Running clean_args tests on {args.host}:{args.port}")
        results = tester.run_test_suite()
        
        print("\n" + "="*50)
        print("TEST RESULTS:")
        print("="*50)
        
        passed = 0
        total = len(results)
        
        for test_name, success in results.items():
            status = "PASS" if success else "FAIL"
            print(f"{test_name:30} {status}")
            if success:
                passed += 1
        
        print("="*50)
        print(f"Total: {passed}/{total} tests passed")
        
        if passed == total:
            print("All tests PASSED!")
            sys.exit(0)
        else:
            print(f"{total - passed} tests FAILED!")
            sys.exit(1)


if __name__ == "__main__":
    main()
