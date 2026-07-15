#!/usr/bin/env python3
import os
import sys
import argparse
import time
import json
import threading
import http.server
import socketserver
import numpy as np

# Default file path
DEFAULT_FILE_PATH = "/tmp/mROS2-data.txt"

# HTML/CSS/JS template for web visualizer
HTML_TEMPLATE = """<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <meta name="description" content="mROS 2 Occupancy Grid Map Live Visualizer">
    <title>mROS 2 Map Visualizer</title>
    <style>
        @import url('https://fonts.googleapis.com/css2?family=Outfit:wght@300;400;600;800&family=JetBrains+Mono:wght@400;700&display=swap');

        :root {
            --bg-color: #0f172a;
            --card-bg: rgba(30, 41, 59, 0.45);
            --border-color: rgba(255, 255, 255, 0.08);
            --text-color: #f8fafc;
            --text-muted: #94a3b8;
            --accent-color: #4f46e5;
            --accent-glow: rgba(79, 70, 229, 0.3);
            --success-color: #22c55e;
            --danger-color: #ef4444;
        }

        body {
            margin: 0;
            padding: 0;
            font-family: 'Outfit', -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
            background: radial-gradient(circle at top right, #1e1b4b 0%, #0f172a 70%);
            color: var(--text-color);
            min-height: 100vh;
            display: flex;
            flex-direction: column;
            overflow-x: hidden;
        }

        .container {
            max-width: 1400px;
            margin: 0 auto;
            padding: 2rem;
            flex-grow: 1;
            display: flex;
            flex-direction: column;
            box-sizing: border-box;
            width: 100%;
        }

        header {
            margin-bottom: 2rem;
            display: flex;
            justify-content: space-between;
            align-items: center;
            flex-wrap: wrap;
            gap: 1rem;
        }

        .title-area h1 {
            font-size: 2.5rem;
            font-weight: 800;
            margin: 0;
            background: linear-gradient(to right, #38bdf8, #818cf8);
            -webkit-background-clip: text;
            -webkit-text-fill-color: transparent;
            letter-spacing: -0.05em;
        }

        .title-area p {
            margin: 0.5rem 0 0 0;
            color: var(--text-muted);
            font-weight: 300;
        }

        .status-badge {
            display: flex;
            align-items: center;
            gap: 0.6rem;
            padding: 0.5rem 1.2rem;
            background: rgba(30, 41, 59, 0.6);
            border: 1px solid var(--border-color);
            border-radius: 9999px;
            font-size: 0.875rem;
            font-weight: 600;
            backdrop-filter: blur(8px);
        }

        .status-dot {
            width: 10px;
            height: 10px;
            border-radius: 50%;
            background-color: var(--danger-color);
            box-shadow: 0 0 8px var(--danger-color);
            transition: all 0.3s ease;
        }

        .status-dot.online {
            background-color: var(--success-color);
            box-shadow: 0 0 12px var(--success-color);
            animation: pulse 2s infinite;
        }

        @keyframes pulse {
            0% { transform: scale(0.9); box-shadow: 0 0 0 0 rgba(34, 197, 94, 0.7); }
            70% { transform: scale(1); box-shadow: 0 0 0 8px rgba(34, 197, 94, 0); }
            100% { transform: scale(0.9); box-shadow: 0 0 0 0 rgba(34, 197, 94, 0); }
        }

        .main-grid {
            display: grid;
            grid-template-columns: 1fr 380px;
            gap: 2rem;
            flex-grow: 1;
            align-items: stretch;
        }

        @media (max-width: 1024px) {
            .main-grid {
                grid-template-columns: 1fr;
            }
        }

        .canvas-panel {
            background: rgba(15, 23, 42, 0.6);
            border: 1px solid var(--border-color);
            border-radius: 1.5rem;
            position: relative;
            overflow: hidden;
            display: flex;
            justify-content: center;
            align-items: center;
            backdrop-filter: blur(12px);
            box-shadow: 0 25px 50px -12px rgba(0, 0, 0, 0.5);
            min-height: 500px;
        }

        .canvas-container {
            width: 100%;
            height: 100%;
            position: absolute;
            top: 0;
            left: 0;
            cursor: grab;
        }

        .canvas-container:active {
            cursor: grabbing;
        }

        canvas {
            image-rendering: pixelated;
            image-rendering: crisp-edges;
        }

        /* Floating HUD on canvas */
        .hud-controls {
            position: absolute;
            bottom: 1.5rem;
            left: 1.5rem;
            display: flex;
            gap: 0.5rem;
            z-index: 10;
            background: rgba(15, 23, 42, 0.85);
            padding: 0.4rem;
            border-radius: 0.8rem;
            border: 1px solid var(--border-color);
            backdrop-filter: blur(8px);
        }

        .hud-btn {
            background: rgba(255, 255, 255, 0.05);
            border: none;
            color: var(--text-color);
            width: 38px;
            height: 38px;
            border-radius: 0.5rem;
            cursor: pointer;
            font-size: 1.2rem;
            display: flex;
            justify-content: center;
            align-items: center;
            transition: all 0.2s ease;
        }

        .hud-btn:hover {
            background: rgba(255, 255, 255, 0.15);
            transform: translateY(-2px);
        }

        .hud-btn:active {
            transform: translateY(0);
        }

        .sidebar {
            display: flex;
            flex-direction: column;
            gap: 1.5rem;
        }

        .card {
            background: var(--card-bg);
            border: 1px solid var(--border-color);
            border-radius: 1.25rem;
            padding: 1.5rem;
            backdrop-filter: blur(12px);
            box-shadow: 0 10px 15px -3px rgba(0, 0, 0, 0.3);
        }

        .card h2 {
            margin-top: 0;
            margin-bottom: 1.25rem;
            font-size: 1.2rem;
            font-weight: 600;
            border-bottom: 1px solid rgba(255, 255, 255, 0.05);
            padding-bottom: 0.6rem;
            display: flex;
            align-items: center;
            gap: 0.6rem;
        }

        .card h2 svg {
            color: #818cf8;
        }

        .stat-row {
            display: flex;
            justify-content: space-between;
            margin-bottom: 0.8rem;
            font-size: 0.95rem;
        }

        .stat-row:last-child {
            margin-bottom: 0;
        }

        .stat-label {
            color: var(--text-muted);
        }

        .stat-value {
            font-family: 'JetBrains Mono', monospace;
            font-weight: 600;
            color: #e2e8f0;
        }

        .btn-group {
            display: grid;
            grid-template-columns: repeat(2, 1fr);
            gap: 0.6rem;
        }

        .btn {
            background: linear-gradient(135deg, #4f46e5 0%, #3730a3 100%);
            color: white;
            border: none;
            padding: 0.75rem 1rem;
            border-radius: 0.75rem;
            font-weight: 600;
            font-size: 0.9rem;
            cursor: pointer;
            transition: all 0.2s ease;
            text-align: center;
            box-shadow: 0 4px 6px -1px var(--accent-glow);
            font-family: inherit;
        }

        .btn:hover {
            filter: brightness(1.1);
            transform: translateY(-2px);
        }

        .btn-secondary {
            background: rgba(255, 255, 255, 0.05);
            color: var(--text-color);
            border: 1px solid rgba(255, 255, 255, 0.1);
            box-shadow: none;
        }

        .btn-secondary:hover {
            background: rgba(255, 255, 255, 0.12);
        }

        .control-item {
            margin-bottom: 1.2rem;
        }

        .control-item:last-child {
            margin-bottom: 0;
        }

        .control-item label {
            display: block;
            margin-bottom: 0.5rem;
            font-size: 0.85rem;
            color: var(--text-muted);
        }

        select, input[type="range"] {
            width: 100%;
            padding: 0.6rem;
            background: rgba(15, 23, 42, 0.7);
            border: 1px solid rgba(255, 255, 255, 0.1);
            border-radius: 0.5rem;
            color: white;
            outline: none;
            box-sizing: border-box;
            font-family: inherit;
            font-size: 0.9rem;
        }

        .toggle-switch {
            display: flex;
            justify-content: space-between;
            align-items: center;
        }

        /* Custom toggle switch */
        .switch {
            position: relative;
            display: inline-block;
            width: 44px;
            height: 24px;
        }

        .switch input {
            opacity: 0;
            width: 0;
            height: 0;
        }

        .slider {
            position: absolute;
            cursor: pointer;
            top: 0;
            left: 0;
            right: 0;
            bottom: 0;
            background-color: rgba(255,255,255,0.1);
            transition: .3s;
            border-radius: 24px;
        }

        .slider:before {
            position: absolute;
            content: "";
            height: 18px;
            width: 18px;
            left: 3px;
            bottom: 3px;
            background-color: white;
            transition: .3s;
            border-radius: 50%;
        }

        input:checked + .slider {
            background-color: var(--accent-color);
        }

        input:checked + .slider:before {
            transform: translateX(20px);
        }

        footer {
            margin-top: auto;
            padding: 2rem 0;
            text-align: center;
            font-size: 0.85rem;
            color: var(--text-muted);
            border-top: 1px solid rgba(255, 255, 255, 0.03);
        }

        .doc-section {
            font-size: 0.825rem;
            color: var(--text-muted);
            line-height: 1.6;
        }

        .doc-section code {
            background: rgba(15, 23, 42, 0.5);
            padding: 0.15rem 0.35rem;
            border-radius: 0.25rem;
            font-family: 'JetBrains Mono', monospace;
            color: #38bdf8;
            font-size: 0.8rem;
        }
    </style>
</head>
<body>
    <div class="container">
        <header>
            <div class="title-area">
                <h1 id="main-title">mROS 2 Map Visualizer</h1>
                <p>Real-time /map OccupancyGrid visualization dashboard</p>
            </div>
            <div class="status-badge">
                <div class="status-dot" id="status-indicator"></div>
                <span id="status-text">OFFLINE</span>
            </div>
        </header>

        <div class="main-grid">
            <!-- Canvas Panel -->
            <div class="canvas-panel" id="canvas-panel-div">
                <div class="canvas-container" id="canvas-container-div">
                    <canvas id="map-canvas"></canvas>
                </div>
                <!-- HUD Zoom Controls -->
                <div class="hud-controls">
                    <button class="hud-btn" onclick="zoomIn()" title="Zoom In">+</button>
                    <button class="hud-btn" onclick="zoomOut()" title="Zoom Out">-</button>
                    <button class="hud-btn" onclick="resetView()" title="Fit to screen">⛶</button>
                </div>
            </div>

            <!-- Sidebar -->
            <div class="sidebar">
                <!-- Map Info Card -->
                <div class="card">
                    <h2>
                        <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="10"></circle><line x1="12" y1="16" x2="12" y2="12"></line><line x1="12" y1="8" x2="12.01" y2="8"></line></svg>
                        Map Information
                    </h2>
                    <div class="stat-row">
                        <span class="stat-label">Grid Dimensions</span>
                        <span class="stat-value" id="val-dim">-</span>
                    </div>
                    <div class="stat-row">
                        <span class="stat-label">Resolution</span>
                        <span class="stat-value" id="val-res">-</span>
                    </div>
                    <div class="stat-row">
                        <span class="stat-label">Load Timestamp</span>
                        <span class="stat-value" id="val-time">-</span>
                    </div>
                    <div class="stat-row">
                        <span class="stat-label">Last Render</span>
                        <span class="stat-value" id="val-updated">-</span>
                    </div>
                </div>

                <!-- Analysis Card -->
                <div class="card">
                    <h2>
                        <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21.21 15.89A10 10 0 1 1 8 2.83"></path><path d="M22 12A10 10 0 0 0 12 2v10z"></path></svg>
                        Area Analysis
                    </h2>
                    <div class="stat-row">
                        <span class="stat-label">Free Area (0)</span>
                        <span class="stat-value" id="val-free">-</span>
                    </div>
                    <div class="stat-row">
                        <span class="stat-label">Obstacles (100)</span>
                        <span class="stat-value" id="val-occupied">-</span>
                    </div>
                    <div class="stat-row">
                        <span class="stat-label">Unexplored (-1)</span>
                        <span class="stat-value" id="val-unknown">-</span>
                    </div>
                </div>

                <!-- Settings Card -->
                <div class="card">
                    <h2>
                        <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"></circle><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"></path></svg>
                        Render Settings
                    </h2>
                    <div class="control-item">
                        <label for="colormap-select">Theme Palette</label>
                        <select id="colormap-select" onchange="changeColormap()">
                            <option value="classic">Classic ROS (Grayscale)</option>
                            <option value="cyber">Cyber Neon (Cyan/Purple)</option>
                            <option value="thermal">Thermal Heatmap (Blue/Red)</option>
                            <option value="forest">Forest Terrain (Green/Brown)</option>
                            <option value="matrix">Matrix (Black/Green)</option>
                        </select>
                    </div>
                    <div class="control-item">
                        <label for="rotation-select">Rotation</label>
                        <select id="rotation-select" onchange="changeRotation()">
                            <option value="0">0° (No Rotation)</option>
                            <option value="90">90° Clockwise</option>
                            <option value="180">180°</option>
                            <option value="270">270° Clockwise</option>
                        </select>
                    </div>
                    <div class="control-item toggle-switch">
                        <span style="font-size: 0.875rem; color: var(--text-muted);">Vertical Flip</span>
                        <label class="switch">
                            <input type="checkbox" id="vflip-checkbox" onchange="toggleVFlip()">
                            <span class="slider"></span>
                        </label>
                    </div>
                    <div class="control-item toggle-switch" style="margin-top: 1rem;">
                        <span style="font-size: 0.875rem; color: var(--text-muted);">Auto Refresh</span>
                        <label class="switch">
                            <input type="checkbox" id="refresh-checkbox" checked onchange="toggleRefresh()">
                            <span class="slider"></span>
                        </label>
                    </div>
                    <div class="control-item" id="interval-container" style="margin-top: 1rem;">
                        <label>Update Mode: <span id="interval-val" style="color: #38bdf8; font-weight: 600;">Real-time (SSE)</span></label>
                    </div>
                    <div class="btn-group" style="margin-top: 1.25rem;">
                        <button class="btn btn-secondary" onclick="resetView()">Reset View</button>
                        <button class="btn" onclick="fetchData()">Refresh Now</button>
                    </div>
                    <div class="btn-group" style="margin-top: 0.6rem;">
                        <button class="btn btn-secondary" style="grid-column: span 2;" onclick="exportMapImage()">Export Map Image</button>
                    </div>
                </div>

                <!-- Info Box -->
                <div class="card doc-section">
                    <p><strong>Note:</strong> Map data is parsed from <code>/tmp/mROS2-data.txt</code>, generated dynamically by the <code>occupancy_grid_node</code> application.</p>
                    <p>Click & drag to <strong>pan</strong>, and use the mouse wheel to <strong>zoom</strong>.</p>
                </div>
            </div>
        </div>

        <footer>
            mROS 2 Occupancy Grid Visualizer — Built with 🤍 for ROS 2 & embedded devices
        </footer>
    </div>

    <script>
        const canvas = document.getElementById('map-canvas');
        const ctx = canvas.getContext('2d');
        const container = document.getElementById('canvas-container-div');
        const statusDot = document.getElementById('status-indicator');
        const statusText = document.getElementById('status-text');

        let zoom = 1.0;
        let panX = 0;
        let panY = 0;
        let isDragging = false;
        let startX = 0;
        let startY = 0;

        let offscreenCanvas = null;
        let offscreenCtx = null;

        let rawMapData = null;
        let mapResolution = 0.05;

        let rotationAngle = 0;
        let vFlip = false;
        let autoRefresh = true;
        let eventSource = null;
        let isFirstLoad = true;

        // Color palettes mapping function
        const COLORMAPS = {
            classic: (val) => {
                if (val === -1) return [120, 120, 120, 255]; // Gray (unknown)
                if (val === 0) return [255, 255, 255, 255];  // White (free)
                if (val === 100) return [0, 0, 0, 255];       // Black (occupied)
                let gray = Math.round(255 - (val * 2.55));
                return [gray, gray, gray, 255];
            },
            cyber: (val) => {
                if (val === -1) return [15, 23, 42, 255];     // Slate dark (unknown)
                if (val === 0) return [30, 41, 59, 255];      // Dark gray (free)
                if (val === 100) return [34, 211, 238, 255];  // Cyber cyan (occupied)
                // Interpolated cyan glow
                let g = Math.round(41 + val * (211 - 41) / 100);
                let b = Math.round(59 + val * (238 - 59) / 100);
                return [0, g, b, 255];
            },
            thermal: (val) => {
                if (val === -1) return [15, 23, 42, 255];
                if (val === 0) return [37, 99, 235, 255];     // Deep Blue (free)
                if (val === 100) return [239, 68, 68, 255];    // Neon Red (occupied)
                // Interpolate Blue to Red
                let r = Math.round(37 + val * (239 - 37) / 100);
                let g = Math.round(99 + val * (68 - 99) / 100);
                let b = Math.round(235 + val * (68 - 235) / 100);
                return [r, g, b, 255];
            },
            forest: (val) => {
                if (val === -1) return [44, 30, 18, 255];      // Forest brown (unknown)
                if (val === 0) return [16, 185, 129, 255];     // Emerald green (free)
                if (val === 100) return [100, 116, 139, 255];  // Slate gray (occupied)
                let r = Math.round(16 + val * (100 - 16) / 100);
                let g = Math.round(185 + val * (116 - 185) / 100);
                let b = Math.round(129 + val * (139 - 129) / 100);
                return [r, g, b, 255];
            },
            matrix: (val) => {
                if (val === -1) return [0, 10, 0, 255];
                if (val === 0) return [0, 35, 0, 255];         // Very dark green (free)
                if (val === 100) return [34, 197, 94, 255];    // Bright matrix green (occupied)
                let g = Math.round(35 + val * (197 - 35) / 100);
                return [0, g, 0, 255];
            }
        };

        function resizeCanvas() {
            canvas.width = container.clientWidth;
            canvas.height = container.clientHeight;
            draw();
        }

        window.addEventListener('resize', resizeCanvas);

        // Center map inside view
        function centerMap(mapW, mapH) {
            const scaleX = (canvas.width * 0.85) / mapW;
            const scaleY = (canvas.height * 0.85) / mapH;
            zoom = Math.min(scaleX, scaleY);
            if (zoom < 0.05) zoom = 1.0;
            
            panX = (canvas.width - mapW * zoom) / 2;
            panY = (canvas.height - mapH * zoom) / 2;
        }

        function resetView() {
            if (rawMapData) {
                centerMap(rawMapData.width, rawMapData.height);
                draw();
            }
        }

        // Mouse pan & zoom handlers
        container.addEventListener('mousedown', (e) => {
            isDragging = true;
            startX = e.clientX - panX;
            startY = e.clientY - panY;
            container.style.cursor = 'grabbing';
        });

        window.addEventListener('mouseup', () => {
            isDragging = false;
            container.style.cursor = 'grab';
        });

        container.addEventListener('mousemove', (e) => {
            if (!isDragging) return;
            panX = e.clientX - startX;
            panY = e.clientY - startY;
            draw();
        });

        container.addEventListener('wheel', (e) => {
            e.preventDefault();
            const zoomIntensity = 0.08;
            const mouseRect = container.getBoundingClientRect();
            const mouseX = e.clientX - mouseRect.left;
            const mouseY = e.clientY - mouseRect.top;
            
            const mapX = (mouseX - panX) / zoom;
            const mapY = (mouseY - panY) / zoom;
            
            const zoomFactor = e.deltaY < 0 ? (1 + zoomIntensity) : (1 - zoomIntensity);
            zoom = Math.max(0.05, Math.min(150, zoom * zoomFactor));
            
            panX = mouseX - mapX * zoom;
            panY = mouseY - mapY * zoom;
            
            draw();
        }, { passive: false });

        // Touch support for tablets/mobiles
        container.addEventListener('touchstart', (e) => {
            if (e.touches.length === 1) {
                isDragging = true;
                startX = e.touches[0].clientX - panX;
                startY = e.touches[0].clientY - panY;
            }
        });

        container.addEventListener('touchend', () => {
            isDragging = false;
        });

        container.addEventListener('touchmove', (e) => {
            if (!isDragging || e.touches.length !== 1) return;
            panX = e.touches[0].clientX - startX;
            panY = e.touches[0].clientY - startY;
            draw();
        });

        // Zoom helpers
        function zoomIn() {
            const centerX = canvas.width / 2;
            const centerY = canvas.height / 2;
            const mapX = (centerX - panX) / zoom;
            const mapY = (centerY - panY) / zoom;
            zoom = Math.min(150, zoom * 1.25);
            panX = centerX - mapX * zoom;
            panY = centerY - mapY * zoom;
            draw();
        }

        function zoomOut() {
            const centerX = canvas.width / 2;
            const centerY = canvas.height / 2;
            const mapX = (centerX - panX) / zoom;
            const mapY = (centerY - panY) / zoom;
            zoom = Math.max(0.05, zoom / 1.25);
            panX = centerX - mapX * zoom;
            panY = centerY - mapY * zoom;
            draw();
        }

        // Draw routine
        function draw() {
            ctx.clearRect(0, 0, canvas.width, canvas.height);
            if (!offscreenCanvas) return;

            ctx.save();
            ctx.translate(panX, panY);
            ctx.scale(zoom, zoom);

            // Apply orientation rotates/flips relative to center of the map
            ctx.translate(offscreenCanvas.width / 2, offscreenCanvas.height / 2);
            if (vFlip) ctx.scale(1, -1);
            ctx.rotate(rotationAngle * Math.PI / 180);
            ctx.translate(-offscreenCanvas.width / 2, -offscreenCanvas.height / 2);

            // Crisp pixel art style rendering
            ctx.imageSmoothingEnabled = false;
            ctx.msImageSmoothingEnabled = false;
            ctx.webkitImageSmoothingEnabled = false;
            ctx.drawImage(offscreenCanvas, 0, 0);

            ctx.restore();
        }

        // Render raw data onto offscreen canvas
        function renderMapToOffscreen(mapData) {
            const w = mapData.width;
            const h = mapData.height;
            
            if (!offscreenCanvas || offscreenCanvas.width !== w || offscreenCanvas.height !== h) {
                offscreenCanvas = document.createElement('canvas');
                offscreenCanvas.width = w;
                offscreenCanvas.height = h;
                offscreenCtx = offscreenCanvas.getContext('2d');
            }

            const imgData = offscreenCtx.createImageData(w, h);
            const selectElement = document.getElementById('colormap-select');
            const colormapName = selectElement ? selectElement.value : 'classic';
            const colorFunc = COLORMAPS[colormapName] || COLORMAPS.classic;

            const grid = mapData.data;
            for (let i = 0; i < grid.length; i++) {
                const val = grid[i];
                const rgba = colorFunc(val);
                const idx = i * 4;
                imgData.data[idx] = rgba[0];
                imgData.data[idx+1] = rgba[1];
                imgData.data[idx+2] = rgba[2];
                imgData.data[idx+3] = rgba[3];
            }

            offscreenCtx.putImageData(imgData, 0, 0);
        }

        // Process grid and calculate stats
        function updateStats(mapData) {
            document.getElementById('val-dim').textContent = `${mapData.width} × ${mapData.height}`;
            document.getElementById('val-res').textContent = `${(mapData.resolution * 100).toFixed(1)} cm/cell (${mapData.resolution.toFixed(3)} m)`;
            document.getElementById('val-time').textContent = mapData.map_load_time;
            document.getElementById('val-updated').textContent = new Date().toLocaleTimeString();

            // Calculate cell counts
            let free = 0;
            let occupied = 0;
            let unknown = 0;
            const data = mapData.data;
            const total = data.length;

            for (let i = 0; i < total; i++) {
                if (data[i] === 0) free++;
                else if (data[i] === 100) occupied++;
                else unknown++;
            }

            const cellArea = mapData.resolution * mapData.resolution;
            const freeArea = (free * cellArea).toFixed(1);
            const occArea = (occupied * cellArea).toFixed(1);
            const unkArea = (unknown * cellArea).toFixed(1);

            document.getElementById('val-free').textContent = `${free.toLocaleString()} cells (${freeArea} m²)`;
            document.getElementById('val-occupied').textContent = `${occupied.toLocaleString()} cells (${occArea} m²)`;
            document.getElementById('val-unknown').textContent = `${unknown.toLocaleString()} cells (${unkArea} m²)`;
        }

        // Fetch API
        function fetchData() {
            fetch('/api/map')
                .then(response => {
                    if (!response.ok) {
                        throw new Error('Offline or file not found');
                    }
                    return response.json();
                })
                .then(data => {
                    if (data.status === 'online') {
                        statusDot.className = 'status-dot online';
                        statusText.textContent = 'ONLINE';
                        
                        rawMapData = data;
                        mapResolution = data.resolution;
                        
                        renderMapToOffscreen(data);
                        updateStats(data);
                        
                        if (isFirstLoad) {
                            centerMap(data.width, data.height);
                            isFirstLoad = false;
                        }
                        draw();
                    } else {
                        setOffline();
                    }
                })
                .catch(err => {
                    console.warn(err);
                    setOffline();
                });
        }

        function setOffline() {
            statusDot.className = 'status-dot';
            statusText.textContent = 'OFFLINE';
        }

        // Stream API (SSE)
        function startStreaming() {
            if (eventSource) return;
            eventSource = new EventSource('/api/map/stream');
            eventSource.onmessage = function(event) {
                try {
                    const data = JSON.parse(event.data);
                    if (data.status === 'online') {
                        statusDot.className = 'status-dot online';
                        statusText.textContent = 'ONLINE';
                        
                        rawMapData = data;
                        mapResolution = data.resolution;
                        
                        renderMapToOffscreen(data);
                        updateStats(data);
                        
                        if (isFirstLoad) {
                            centerMap(data.width, data.height);
                            isFirstLoad = false;
                        }
                        draw();
                    } else {
                        setOffline();
                    }
                } catch (e) {
                    console.error("Error parsing SSE data", e);
                }
            };
            eventSource.onerror = function(err) {
                console.warn("EventSource connection lost, retrying...");
                setOffline();
            };
        }

        function stopStreaming() {
            if (eventSource) {
                eventSource.close();
                eventSource = null;
            }
        }

        // Event callbacks for Settings controls
        function changeColormap() {
            if (rawMapData) {
                renderMapToOffscreen(rawMapData);
                draw();
            }
        }

        function changeRotation() {
            const rotSelect = document.getElementById('rotation-select');
            rotationAngle = parseInt(rotSelect.value) || 0;
            draw();
        }

        function toggleVFlip() {
            vFlip = document.getElementById('vflip-checkbox').checked;
            draw();
        }

        function toggleRefresh() {
            autoRefresh = document.getElementById('refresh-checkbox').checked;
            if (autoRefresh) {
                startStreaming();
            } else {
                stopStreaming();
            }
        }


        function exportMapImage() {
            if (!offscreenCanvas) return;
            const link = document.createElement('a');
            link.download = `mros2_map_${Date.now()}.png`;
            link.href = offscreenCanvas.toDataURL("image/png");
            link.click();
        }

        // Initialize App
        resizeCanvas();
        fetchData();
        if (autoRefresh) {
            startStreaming();
        }
    </script>
</body>
</html>
"""

def read_map_data(file_path):
    if not os.path.exists(file_path):
        return None
    try:
        # Check size to avoid reading empty files
        if os.path.getsize(file_path) == 0:
            return None

        with open(file_path, "r") as f:
            lines = f.read().splitlines()
        
        if len(lines) < 5:
            return None
            
        width = int(lines[0])
        height = int(lines[1])
        resolution = float(lines[2])
        map_load_time = int(lines[3])
        
        # Parse comma-separated numbers on line 5
        data_line = lines[4].strip()
        if data_line.endswith(','):
            data_line = data_line[:-1]
            
        if not data_line:
            return None
            
        data = [int(x) for x in data_line.split(',')]
        
        if len(data) != width * height:
            # File may be partially written, ignore this read
            return None
            
        return {
            "width": width,
            "height": height,
            "resolution": resolution,
            "map_load_time": map_load_time,
            "data": data
        }
    except Exception as e:
        # Avoid crashing during compilation / file-write races
        return None

def run_web_server(file_path, port=8080):
    global FILE_PATH
    FILE_PATH = file_path
    
    class MapHTTPRequestHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            # Suppress normal request logging to keep console clean
            pass

        def do_GET(self):
            if self.path == '/':
                content = HTML_TEMPLATE.encode('utf-8')
                self.send_response(200)
                self.send_header('Content-type', 'text/html; charset=utf-8')
                self.send_header('Content-Length', str(len(content)))
                self.send_header('Connection', 'close')
                self.end_headers()
                self.wfile.write(content)
            elif self.path == '/api/map':
                map_data = read_map_data(FILE_PATH)
                if map_data is None:
                    response_data = json.dumps({"status": "offline", "message": "Waiting for map data to be written..."}).encode('utf-8')
                else:
                    response_dict = {
                        "status": "online",
                        "width": map_data["width"],
                        "height": map_data["height"],
                        "resolution": map_data["resolution"],
                        "map_load_time": map_data["map_load_time"],
                        "data": map_data["data"]
                    }
                    response_data = json.dumps(response_dict).encode('utf-8')
                
                self.send_response(200)
                self.send_header('Content-type', 'application/json')
                self.send_header('Content-Length', str(len(response_data)))
                self.send_header('Connection', 'close')
                self.end_headers()
                self.wfile.write(response_data)
            elif self.path == '/api/map/stream':
                self.send_response(200)
                self.send_header('Content-type', 'text/event-stream')
                self.send_header('Cache-Control', 'no-cache')
                self.send_header('Connection', 'keep-alive')
                self.send_header('Access-Control-Allow-Origin', '*')
                self.end_headers()
                
                last_mtime = 0
                last_ping = time.time()
                try:
                    while True:
                        now = time.time()
                        # Send keep-alive comment every 10 seconds
                        if now - last_ping > 10.0:
                            try:
                                self.wfile.write(b": ping\n\n")
                                self.wfile.flush()
                            except (ConnectionResetError, BrokenPipeError, OSError):
                                break
                            last_ping = now
                            
                        if os.path.exists(FILE_PATH):
                            try:
                                mtime = os.path.getmtime(FILE_PATH)
                                if mtime != last_mtime:
                                    last_mtime = mtime
                                    map_data = read_map_data(FILE_PATH)
                                    if map_data is not None:
                                        response_dict = {
                                            "status": "online",
                                            "width": map_data["width"],
                                            "height": map_data["height"],
                                            "resolution": map_data["resolution"],
                                            "map_load_time": map_data["map_load_time"],
                                            "data": map_data["data"]
                                        }
                                        data_str = json.dumps(response_dict)
                                        self.wfile.write(f"data: {data_str}\n\n".encode('utf-8'))
                                        self.wfile.flush()
                            except Exception as e:
                                pass
                        time.sleep(0.05)
                except (ConnectionResetError, BrokenPipeError, OSError):
                    pass
            else:
                self.send_response(404)
                self.send_header('Connection', 'close')
                self.end_headers()

    server_address = ('', port)
    # Allow address reuse to avoid port blocking on restart
    socketserver.ThreadingTCPServer.allow_reuse_address = True
    try:
        with socketserver.ThreadingTCPServer(server_address, MapHTTPRequestHandler) as httpd:
            print(f"==================================================")
            print(f" mROS 2 Web Map Visualizer is running!")
            print(f" Open your browser and visit:")
            print(f"   http://localhost:{port}")
            print(f"==================================================")
            print(f" Reading map data from: {file_path}")
            print(f" Press Ctrl+C to terminate.")
            httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nWeb server stopped.")
    except Exception as e:
        print(f"Server error: {e}")

def run_matplotlib_gui(file_path, interval=1.0):
    try:
        import matplotlib.pyplot as plt
        from matplotlib.animation import FuncAnimation
    except ImportError:
        print("Error: Matplotlib is required for GUI mode. Install it via 'pip install matplotlib'.")
        return
        
    print(f"Starting Matplotlib GUI. Reading from: {file_path}")
    
    fig, ax = plt.subplots(figsize=(8, 8))
    fig.canvas.manager.set_window_title('mROS 2 Map Visualizer')
    
    im = [None]
    
    def update(frame):
        map_data = read_map_data(file_path)
        if map_data is None:
            ax.set_title("Waiting for map data to be written...")
            return
            
        w, h = map_data["width"], map_data["height"]
        data_2d = np.array(map_data["data"]).reshape((h, w))
        
        # Color mapping: -1 -> Gray (128), 0 -> White (255), 100 -> Black (0)
        rgb = np.zeros((h, w, 3), dtype=np.uint8)
        rgb[data_2d == -1] = [128, 128, 128]
        rgb[data_2d == 0] = [255, 255, 255]
        rgb[data_2d == 100] = [0, 0, 0]
        
        # Intermediate probability grids
        mask = (data_2d > 0) & (data_2d < 100)
        if np.any(mask):
            for i in range(1, 100):
                val_mask = data_2d == i
                val_gray = int(255 - (i * 2.55))
                rgb[val_mask] = [val_gray, val_gray, val_gray]
                
        if im[0] is None:
            im[0] = ax.imshow(rgb, interpolation='nearest')
        else:
            im[0].set_data(rgb)
            
        ax.set_title(f"mROS 2 Map - {w}x{h} ({map_data['resolution']:.2f} m/cell)\nLoad Time: {map_data['map_load_time']}")
        fig.canvas.draw_idle()

    # Repeat function call every interval seconds
    ani = FuncAnimation(fig, update, interval=int(interval * 1000), cache_frame_data=False)
    plt.show()

def run_opencv_gui(file_path, interval=1.0):
    try:
        import cv2
    except ImportError:
        print("Error: OpenCV is required for CV mode. Install it via 'pip install opencv-python'.")
        return
        
    print(f"Starting OpenCV GUI. Reading from: {file_path}")
    print("Press ESC or 'q' to exit the window.")
    
    cv2.namedWindow("mROS 2 Map Visualizer", cv2.WINDOW_NORMAL)
    
    last_mtime = 0
    while True:
        if os.path.exists(file_path):
            try:
                mtime = os.path.getmtime(file_path)
                if mtime != last_mtime:
                    last_mtime = mtime
                    map_data = read_map_data(file_path)
                    if map_data is not None:
                        w, h = map_data["width"], map_data["height"]
                        data_2d = np.array(map_data["data"]).reshape((h, w))
                        
                        # Create BGR image
                        bgr = np.zeros((h, w, 3), dtype=np.uint8)
                        bgr[data_2d == -1] = [128, 128, 128] # Gray
                        bgr[data_2d == 0] = [255, 255, 255] # White
                        bgr[data_2d == 100] = [0, 0, 0]    # Black
                        
                        # Probability cells
                        mask = (data_2d > 0) & (data_2d < 100)
                        if np.any(mask):
                            for i in range(1, 100):
                                val_mask = data_2d == i
                                val_gray = int(255 - (i * 2.55))
                                bgr[val_mask] = [val_gray, val_gray, val_gray]
                                
                        # Scaling for better viewing in desktop
                        scale = max(1, 800 // max(w, h))
                        if scale > 1:
                            disp_img = cv2.resize(bgr, (w * scale, h * scale), interpolation=cv2.INTER_NEAREST)
                        else:
                            disp_img = bgr
                            
                        cv2.imshow("mROS 2 Map Visualizer", disp_img)
            except Exception as e:
                pass
                
        key = cv2.waitKey(int(interval * 1000)) & 0xFF
        if key == 27 or key == ord('q'):
            break
            
    cv2.destroyAllWindows()

def save_map_image(file_path, output_path="map_visualizer.png"):
    map_data = read_map_data(file_path)
    if map_data is None:
        print(f"Error: Map file '{file_path}' does not exist or has not been populated yet.")
        return False
        
    w, h = map_data["width"], map_data["height"]
    data_2d = np.array(map_data["data"]).reshape((h, w))
    
    # Create RGB array
    rgb = np.zeros((h, w, 3), dtype=np.uint8)
    rgb[data_2d == -1] = [128, 128, 128]
    rgb[data_2d == 0] = [255, 255, 255]
    rgb[data_2d == 100] = [0, 0, 0]
    
    mask = (data_2d > 0) & (data_2d < 100)
    if np.any(mask):
        for i in range(1, 100):
            val_mask = data_2d == i
            val_gray = int(255 - (i * 2.55))
            rgb[val_mask] = [val_gray, val_gray, val_gray]
            
    try:
        from PIL import Image
        img = Image.fromarray(rgb)
        img.save(output_path)
        print(f"Success: Saved map image to '{output_path}'")
        return True
    except ImportError:
        # Fallback to OpenCV if PIL is not present
        try:
            import cv2
            bgr = cv2.cvtColor(rgb, cv2.COLOR_RGB2BGR)
            cv2.imwrite(output_path, bgr)
            print(f"Success (OpenCV): Saved map image to '{output_path}'")
            return True
        except ImportError:
            print("Error: Either PIL (Pillow) or OpenCV (cv2) is required to save maps as images.")
            return False

def main():
    parser = argparse.ArgumentParser(description="mROS 2 Map Visualizer App")
    parser.add_argument("--mode", type=str, choices=["web", "gui", "cv", "save"], default="web",
                        help="Visualization mode: 'web' (zero-dependency local web app, default), 'gui' (Matplotlib window), 'cv' (OpenCV window), 'save' (saves a PNG image once)")
    parser.add_argument("--file", type=str, default=DEFAULT_FILE_PATH,
                        help=f"Path to the generated map data text file (default: {DEFAULT_FILE_PATH})")
    parser.add_argument("--port", type=int, default=8080,
                        help="Port for the web server (default: 8080)")
    parser.add_argument("--interval", type=float, default=1.0,
                        help="Polling interval in seconds for gui/cv modes (default: 1.0)")
    parser.add_argument("--output", type=str, default="map_visualizer.png",
                        help="Output image path for 'save' mode (default: map_visualizer.png)")
    
    args = parser.parse_args()
    
    if args.mode == "web":
        run_web_server(args.file, args.port)
    elif args.mode == "gui":
        run_matplotlib_gui(args.file, args.interval)
    elif args.mode == "cv":
        run_opencv_gui(args.file, args.interval)
    elif args.mode == "save":
        save_map_image(args.file, args.output)

if __name__ == "__main__":
    main()
