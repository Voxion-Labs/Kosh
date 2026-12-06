package main

import (
	"compress/gzip"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
)

func TestPingEndpoint(t *testing.T) {
	req := httptest.NewRequest(http.MethodGet, "/ping", nil)
	w := httptest.NewRecorder()

	mux := http.NewServeMux()
	mux.HandleFunc("/ping", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/plain; charset=utf-8")
		io.WriteString(w, "pong")
	})

	mux.ServeHTTP(w, req)
	resp := w.Result()

	if resp.StatusCode != http.StatusOK {
		t.Fatalf("expected 200 OK, got %d", resp.StatusCode)
	}

	body, _ := io.ReadAll(resp.Body)
	if string(body) != "pong" {
		t.Fatalf("expected 'pong', got '%s'", string(body))
	}
}

func TestProxyMissingURL(t *testing.T) {
	req := httptest.NewRequest(http.MethodGet, "/proxy", nil)
	w := httptest.NewRecorder()

	proxyHandler(w, req)
	resp := w.Result()

	if resp.StatusCode != http.StatusBadRequest {
		t.Fatalf("expected 400 Bad Request, got %d", resp.StatusCode)
	}

	// Verify CORS header is set
	if origin := resp.Header.Get("Access-Control-Allow-Origin"); origin != "*" {
		t.Errorf("expected Access-Control-Allow-Origin '*', got '%s'", origin)
	}
}

func TestProxySuccess(t *testing.T) {
	// Setup mock upstream target server
	targetServer := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
		io.WriteString(w, "<!DOCTYPE html><html><body><h1>Hello World</h1><p>Test paragraph</p></body></html>")
	}))
	defer targetServer.Close()

	req := httptest.NewRequest(http.MethodGet, "/proxy?url="+targetServer.URL, nil)
	w := httptest.NewRecorder()

	proxyHandler(w, req)
	resp := w.Result()

	if resp.StatusCode != http.StatusOK {
		t.Fatalf("expected 200 OK, got %d", resp.StatusCode)
	}

	if origin := resp.Header.Get("Access-Control-Allow-Origin"); origin != "*" {
		t.Errorf("expected Access-Control-Allow-Origin '*', got '%s'", origin)
	}

	body, _ := io.ReadAll(resp.Body)
	bodyStr := string(body)
	if !strings.Contains(bodyStr, "<h1>Hello World</h1>") {
		t.Fatalf("expected response body to contain target HTML, got: %s", bodyStr)
	}
}

func TestProxyOptionsCORS(t *testing.T) {
	req := httptest.NewRequest(http.MethodOptions, "/proxy", nil)
	w := httptest.NewRecorder()

	proxyHandler(w, req)
	resp := w.Result()

	if resp.StatusCode != http.StatusOK {
		t.Fatalf("expected 200 OK for OPTIONS, got %d", resp.StatusCode)
	}

	if origin := resp.Header.Get("Access-Control-Allow-Origin"); origin != "*" {
		t.Errorf("expected Access-Control-Allow-Origin '*', got '%s'", origin)
	}
}

func TestGzipMiddleware(t *testing.T) {
	handler := buildHandler()

	// 1. With Accept-Encoding: gzip on /ping
	req := httptest.NewRequest(http.MethodGet, "/ping", nil)
	req.Header.Set("Accept-Encoding", "gzip, deflate")
	w := httptest.NewRecorder()
	handler.ServeHTTP(w, req)
	resp := w.Result()
	if resp.Header.Get("Content-Encoding") != "gzip" {
		t.Fatalf("expected Content-Encoding gzip, got '%s'", resp.Header.Get("Content-Encoding"))
	}
	gr, err := gzip.NewReader(resp.Body)
	if err != nil {
		t.Fatalf("failed to open gzip reader: %v", err)
	}
	defer gr.Close()
	decoded, err := io.ReadAll(gr)
	if err != nil {
		t.Fatalf("failed to read gzip body: %v", err)
	}
	if string(decoded) != "pong" {
		t.Fatalf("expected decoded 'pong', got '%s'", string(decoded))
	}

	// 2. Without Accept-Encoding: gzip
	reqPlain := httptest.NewRequest(http.MethodGet, "/ping", nil)
	wPlain := httptest.NewRecorder()
	handler.ServeHTTP(wPlain, reqPlain)
	respPlain := wPlain.Result()
	if enc := respPlain.Header.Get("Content-Encoding"); enc != "" {
		t.Fatalf("expected empty Content-Encoding, got '%s'", enc)
	}
	plainBody, _ := io.ReadAll(respPlain.Body)
	if string(plainBody) != "pong" {
		t.Fatalf("expected plain 'pong', got '%s'", string(plainBody))
	}

	// 3. Static .wasm asset should advertise application/wasm and compress under gzip
	reqWasm := httptest.NewRequest(http.MethodGet, "/sqlite3.wasm", nil)
	reqWasm.Header.Set("Accept-Encoding", "gzip")
	wWasm := httptest.NewRecorder()
	handler.ServeHTTP(wWasm, reqWasm)
	respWasm := wWasm.Result()
	if respWasm.StatusCode == http.StatusOK {
		if ct := respWasm.Header.Get("Content-Type"); !strings.Contains(ct, "application/wasm") {
			t.Errorf("expected application/wasm Content-Type, got '%s'", ct)
		}
		if respWasm.Header.Get("Content-Encoding") != "gzip" {
			t.Errorf("expected Content-Encoding gzip for .wasm, got '%s'", respWasm.Header.Get("Content-Encoding"))
		}
	}
}
