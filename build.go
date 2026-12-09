//go:build ignore
// +build ignore

package main

import (
	"bytes"
	"flag"
	"fmt"
	"html/template"
	"io"
	"log"
	"mime"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	texttmpl "text/template"
	"time"
)

type PageConfig struct {
	Title       string
	Description string
	Version     string
	Port        string
	Year        int
}

var defaultConfig = PageConfig{
	Title:       "Kosh",
	Description: "A high-performance C-dominant security analysis, data crunching, and WebAssembly execution workstation.",
	Version:     "1.0.0",
	Port:        "8080",
	Year:        time.Now().Year(),
}

func main() {
	serveFlag := flag.Bool("serve", false, "Start development server with live template rendering")
	portFlag := flag.String("port", "8080", "Port for dev server")
	extOnly := flag.Bool("ext", false, "Only build browser extension files")
	tmplOnly := flag.Bool("tmpl", false, "Only compile HTML and JS from Go templates")
	flag.Parse()

	if *portFlag != "" {
		defaultConfig.Port = *portFlag
	}
	if envPort := os.Getenv("PORT"); envPort != "" {
		defaultConfig.Port = envPort
	}

	if *serveFlag {
		buildAll()
		startDevServer(defaultConfig.Port)
		return
	}

	if *extOnly {
		buildExtension()
		return
	}

	if *tmplOnly {
		buildTemplates()
		buildTerminal()
		return
	}

	buildAll()
}

func buildAll() {
	fmt.Println("==================================================")
	fmt.Println(" Kosh Go Build & Template Engine")
	fmt.Println("==================================================")

	if err := os.MkdirAll("public", 0755); err != nil {
		log.Fatalf("Error creating public directory: %v", err)
	}

	buildTemplates()
	buildTerminal()
	buildExtension()
	ensureSqlite()

	fmt.Println("Build complete. All assets compiled from templates/ into public/.")
}

func buildTemplates() {
	fmt.Println("--> Compiling Go templates (templates/*.tmpl -> public/index.html)...")

	htmlTmpls := []string{
		"templates/layout.tmpl",
		"templates/head.tmpl",
		"templates/styles.tmpl",
		"templates/scripts.tmpl",
		"templates/partials.tmpl",
	}

	t, err := template.ParseFiles(htmlTmpls...)
	if err != nil {
		log.Fatalf("Error parsing HTML templates: %v", err)
	}

	var buf bytes.Buffer
	err = t.ExecuteTemplate(&buf, "layout", defaultConfig)
	if err != nil {
		log.Fatalf("Error executing layout template: %v", err)
	}

	cleanHTML := minifyHTMLInlineAssets(strings.TrimSpace(buf.String())) + "\n"
	err = os.WriteFile(filepath.Join("public", "index.html"), []byte(cleanHTML), 0644)
	if err != nil {
		log.Fatalf("Error writing public/index.html: %v", err)
	}

	fmt.Printf("    Generated public/index.html (%d bytes, CSS/JS minified)\n", len(cleanHTML))
}

func buildTerminal() {
	fmt.Println("--> Compiling terminal emulator (templates/terminal.tmpl + partials -> public/app.js)...")

	t, err := texttmpl.ParseFiles(
		filepath.Join("templates", "terminal.tmpl"),
		filepath.Join("templates", "partials.tmpl"),
	)
	if err != nil {
		log.Fatalf("Error parsing terminal templates: %v", err)
	}

	var buf bytes.Buffer
	if err := t.ExecuteTemplate(&buf, "terminal.tmpl", defaultConfig); err != nil {
		log.Fatalf("Error executing terminal template: %v", err)
	}

	raw := buf.String()
	minified := minifyJS(raw)
	err = os.WriteFile(filepath.Join("public", "app.js"), []byte(minified), 0644)
	if err != nil {
		log.Fatalf("Error writing public/app.js: %v", err)
	}

	fmt.Printf("    Generated public/app.js (%d -> %d bytes)\n", len(raw), len(minified))
}

func buildExtension() {
	fmt.Println("--> Compiling browser extension assets (templates/*.tmpl -> content.js, background.js)...")

	// Compile content.js
	if contentScript, err := os.ReadFile(filepath.Join("templates", "content.tmpl")); err == nil {
		minified := minifyJS(string(contentScript))
		if err := os.WriteFile("content.js", []byte(minified), 0644); err != nil {
			log.Fatalf("Error writing content.js: %v", err)
		}
		fmt.Printf("    Generated content.js (%d -> %d bytes)\n", len(contentScript), len(minified))
	}

	// Compile background.js from background.tmpl + partials.tmpl
	bgTmpl, err := texttmpl.ParseFiles(
		filepath.Join("templates", "background.tmpl"),
		filepath.Join("templates", "partials.tmpl"),
	)
	if err != nil {
		log.Fatalf("Error parsing background templates: %v", err)
	}
	var bgBuf bytes.Buffer
	if err := bgTmpl.ExecuteTemplate(&bgBuf, "background.tmpl", defaultConfig); err != nil {
		log.Fatalf("Error executing background template: %v", err)
	}
	bgRaw := bgBuf.String()
	bgMin := minifyJS(bgRaw)
	if err := os.WriteFile("background.js", []byte(bgMin), 0644); err != nil {
		log.Fatalf("Error writing background.js: %v", err)
	}
	fmt.Printf("    Generated background.js (%d -> %d bytes)\n", len(bgRaw), len(bgMin))
}

func ensureSqlite() {
	sqliteJsPath := filepath.Join("public", "sqlite3.js")
	if _, err := os.Stat(sqliteJsPath); err == nil {
		fmt.Println("    Verified public/sqlite3.js drop-in file.")
		return
	}

	fmt.Println("--> Downloading official SQLite3-WASM drop-in asset to public/sqlite3.js...")
	resp, err := http.Get("https://unpkg.com/@sqlite.org/sqlite-wasm@3.46.1-build1/sqlite-wasm/jswasm/sqlite3.js")
	if err != nil {
		fmt.Printf("    Warning: Could not download sqlite3.js: %v (CDN fallback will be used in browser)\n", err)
		return
	}
	defer resp.Body.Close()

	if resp.StatusCode == http.StatusOK {
		out, err := os.Create(sqliteJsPath)
		if err != nil {
			fmt.Printf("    Warning: Could not create %s: %v\n", sqliteJsPath, err)
			return
		}
		defer out.Close()
		_, _ = io.Copy(out, resp.Body)
		fmt.Println("    Successfully provisioned public/sqlite3.js.")
	}
}

func startDevServer(port string) {
	_ = mime.AddExtensionType(".wasm", "application/wasm")
	_ = mime.AddExtensionType(".js", "application/javascript")

	fmt.Printf("\nServing Kosh with live template pipeline at http://localhost:%s\n", port)
	fmt.Println("Press Ctrl+C to stop.")

	mux := http.NewServeMux()

	mux.HandleFunc("/ping", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/plain; charset=utf-8")
		fmt.Fprint(w, "pong")
	})

	fileServer := http.FileServer(http.Dir("public"))
	mux.HandleFunc("/", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Cache-Control", "no-cache, no-store, must-revalidate")
		w.Header().Set("Pragma", "no-cache")
		w.Header().Set("Expires", "0")
		fileServer.ServeHTTP(w, r)
	})

	log.Fatal(http.ListenAndServe(":"+port, mux))
}

// minifyHTMLInlineAssets minifies inline <style>...</style> and <script>...</script> blocks
// (skipping external <script src="..."> tags).
func minifyHTMLInlineAssets(html string) string {
	html = minifyTagContent(html, "<style>", "</style>", minifyCSS)
	html = minifyTagContent(html, "<script>", "</script>", minifyJS)
	return html
}

func minifyTagContent(src, openTag, closeTag string, fn func(string) string) string {
	var out strings.Builder
	rest := src
	for {
		start := strings.Index(rest, openTag)
		if start < 0 {
			out.WriteString(rest)
			break
		}
		out.WriteString(rest[:start+len(openTag)])
		afterOpen := rest[start+len(openTag):]
		end := strings.Index(afterOpen, closeTag)
		if end < 0 {
			out.WriteString(afterOpen)
			break
		}
		out.WriteString(fn(afterOpen[:end]))
		out.WriteString(closeTag)
		rest = afterOpen[end+len(closeTag):]
	}
	return out.String()
}

// scanQuoted returns the index of the matching closing quote (or len(src)-1) starting from an opening quote at i.
func scanQuoted(src string, i int) int {
	q := src[i]
	n := len(src)
	i++
	for i < n {
		if src[i] == '\\' && i+1 < n {
			i += 2
			continue
		}
		if src[i] == q {
			return i
		}
		i++
	}
	return n - 1
}

// scanRegex returns the index of the closing '/' of a JS regex literal starting at i.
func scanRegex(src string, i int) int {
	n := len(src)
	i++
	inClass := false
	for i < n {
		c := src[i]
		if c == '\\' && i+1 < n {
			i += 2
			continue
		}
		if c == '[' {
			inClass = true
		} else if c == ']' {
			inClass = false
		} else if (c == '/' && !inClass) || c == '\n' {
			return i
		}
		i++
	}
	return n - 1
}

// minifyCSS performs pure-Go state-machine CSS minification without altering quoted strings or calc() spaces.
func minifyCSS(src string) string {
	var out strings.Builder
	out.Grow(len(src))

	n := len(src)
	inSpace := false
	for i := 0; i < n; i++ {
		c := src[i]
		if c == '/' && i+1 < n && src[i+1] == '*' {
			i += 2
			for i+1 < n && !(src[i] == '*' && src[i+1] == '/') {
				i++
			}
			i++
			continue
		}
		if c == '\'' || c == '"' {
			if inSpace && out.Len() > 0 {
				out.WriteByte(' ')
				inSpace = false
			}
			end := scanQuoted(src, i)
			out.WriteString(src[i : end+1])
			i = end
			continue
		}
		if c == ' ' || c == '\t' || c == '\r' || c == '\n' {
			inSpace = true
			continue
		}
		if c == '{' || c == '}' || c == ';' || c == ',' {
			inSpace = false
			if c == '}' {
				s := out.String()
				if len(s) > 0 && s[len(s)-1] == ';' {
					out.Reset()
					out.WriteString(s[:len(s)-1])
				}
			}
			out.WriteByte(c)
			for i+1 < n && (src[i+1] == ' ' || src[i+1] == '\t' || src[i+1] == '\r' || src[i+1] == '\n') {
				i++
			}
			continue
		}
		if inSpace && out.Len() > 0 {
			out.WriteByte(' ')
		}
		inSpace = false
		out.WriteByte(c)
		if c == ':' {
			// Safe to strip whitespace after ':', preserve before ':' (e.g. ".foo :hover")
			for i+1 < n && (src[i+1] == ' ' || src[i+1] == '\t' || src[i+1] == '\r' || src[i+1] == '\n') {
				i++
			}
		}
	}
	return strings.TrimSpace(out.String())
}

// isJSIdentChar reports whether c can appear in a JS identifier or number.
func isJSIdentChar(c byte) bool {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$'
}

// regexCanFollow reports whether '/' can start a JS regex literal based on the previous token.
func regexCanFollow(lastSig byte, lastWord string) bool {
	if lastSig == 0 {
		return true
	}
	switch lastSig {
	case '(', '[', '{', ',', ';', ':', '=', '!', '&', '|', '?', '+', '-', '*', '%', '^', '~', '<', '>', '\n':
		return true
	}
	switch lastWord {
	case "return", "throw", "case", "delete", "void", "typeof", "in", "instanceof", "new", "else", "do", "yield", "await", "export", "default":
		return true
	}
	return false
}

// minifyJS performs single-pass, ASI-preserving pure-Go JS minification.
func minifyJS(src string) string {
	var out strings.Builder
	out.Grow(len(src))

	n := len(src)
	atLineStart := true
	pendingSpace := false
	var lastSig byte
	var wordBuf strings.Builder
	lastWord := ""

	flushWord := func() {
		if wordBuf.Len() > 0 {
			lastWord = wordBuf.String()
			wordBuf.Reset()
		}
	}

	emitPendingSpace := func() {
		if pendingSpace && !atLineStart {
			out.WriteByte(' ')
		}
		pendingSpace = false
	}

	for i := 0; i < n; i++ {
		c := src[i]

		// Line comment // ...
		if c == '/' && i+1 < n && src[i+1] == '/' {
			flushWord()
			i += 2
			for i < n && src[i] != '\n' {
				i++
			}
			if i < n && src[i] == '\n' && !atLineStart {
				out.WriteByte('\n')
				atLineStart = true
				pendingSpace = false
				lastSig = '\n'
			}
			continue
		}

		// Block comment /* ... */
		if c == '/' && i+1 < n && src[i+1] == '*' {
			flushWord()
			hasNL := false
			i += 2
			for i+1 < n && !(src[i] == '*' && src[i+1] == '/') {
				if src[i] == '\n' {
					hasNL = true
				}
				i++
			}
			i++
			if hasNL && !atLineStart {
				out.WriteByte('\n')
				atLineStart = true
				pendingSpace = false
				lastSig = '\n'
			} else if !atLineStart {
				pendingSpace = true
			}
			continue
		}

		// Regex literal /pattern/flags
		if c == '/' && regexCanFollow(lastSig, lastWord) {
			flushWord()
			emitPendingSpace()
			end := scanRegex(src, i)
			out.WriteString(src[i : end+1])
			i = end
			atLineStart = false
			lastSig = '/'
			lastWord = ""
			continue
		}

		// Quoted string or template literal
		if c == '\'' || c == '"' || c == '`' {
			flushWord()
			emitPendingSpace()
			end := scanQuoted(src, i)
			out.WriteString(src[i : end+1])
			i = end
			atLineStart = false
			lastSig = c
			lastWord = ""
			continue
		}

		if c == '\n' {
			flushWord()
			if !atLineStart {
				out.WriteByte('\n')
				atLineStart = true
				lastSig = '\n'
			}
			pendingSpace = false
			continue
		}

		if c == ' ' || c == '\t' || c == '\r' {
			if !atLineStart {
				pendingSpace = true
			}
			continue
		}

		if c == '{' || c == '}' || c == '(' || c == ')' || c == '[' || c == ']' || c == ';' || c == ',' {
			flushWord()
			pendingSpace = false
			out.WriteByte(c)
			atLineStart = false
			lastSig = c
			lastWord = ""
			for i+1 < n && (src[i+1] == ' ' || src[i+1] == '\t') {
				i++
			}
			continue
		}

		emitPendingSpace()
		if isJSIdentChar(c) {
			wordBuf.WriteByte(c)
		} else {
			flushWord()
			lastWord = ""
		}
		lastSig = c
		out.WriteByte(c)
		atLineStart = false
	}

	return strings.TrimRight(out.String(), "\n")
}
