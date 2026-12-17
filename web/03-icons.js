const glyphs={
    reel:'<rect x="2" y="4" width="20" height="16" rx="2.5"/><path fill="currentColor" stroke-width=".8" d="m10 8.5 5.5 3.5-5.5 3.5Z"/><path d="M5.5 4.5v15m13-15v15M2.5 9H5m-2.5 6H5m14-6h2.5M19 15h2.5"/>',
    ground:'<path d="M2 18h20M3 16l5-8 4 6 3-5 6 7M11 5h.01"/><circle cx="16.5" cy="5.5" r="2.1"/>',
    flyby:'<path d="M21 3 3 10l7.4 3.3L14 21 21 3ZM10.4 13.3 21 3M4 16l-2 2m5-1-4 4m5-1-2 2"/>',
    orbit:'<circle cx="12" cy="12" r="7"/><ellipse cx="12" cy="12" rx="11.6" ry="3.7" transform="rotate(-33 12 12)"/><circle cx="20" cy="5" r="1.2" fill="currentColor"/>',
    sound:'<path d="M3 9h4l5-4v14l-5-4H3zM15.5 8.5a5 5 0 0 1 0 7M18.5 5.5a9.4 9.4 0 0 1 0 13"/>',
    mute:'<path d="M3 9h4l5-4v14l-5-4H3zM16 9l5 6m-5 0 5-6"/>',
    stats:'<path d="M2 12h5l3-9 4 18 3-9h5"/>',
    settings:'<path d="M14 2.7l.6 2.1a8 8 0 0 1 2.1 1.3l2.2-.5 1.9 3.3-1.6 1.7a7 7 0 0 1 0 2.8l1.6 1.7-1.9 3.3-2.2-.5a8 8 0 0 1-2.1 1.3l-.6 2.1h-4l-.6-2.1a8 8 0 0 1-2.1-1.3l-2.2.5-1.9-3.3 1.6-1.7a7 7 0 0 1 0-2.8L3.2 8.9l1.9-3.3 2.2.5a8 8 0 0 1 2.1-1.3l.6-2.1Z"/><circle cx="12" cy="12" r="3.2"/>',
    eye:'<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12Z"/><circle cx="12" cy="12" r="3"/>',
    expand:'<path d="M4 9V4h5M4 15v5h5M20 9V4h-5M20 15v5h-5"/>',
    shrink:'<path d="M4 9h5V4M4 15h5v5M20 9h-5V4M20 15h-5v5"/>',
    height:'<path d="M6 7l6-5 6 5M12 2v14M4 20h16M4 15h3M17 15h3"/>',
    velocity:'<path d="M3 18a10 10 0 1 1 18 0M3 13h2m1-6 1 1m5-5v3m6 1-6 7m7-1h2"/><circle cx="12" cy="14" r="1.6"/>',
    accel:'<path d="M3 18 12 9l5 5 5-5M16 9h6v6M3 11l5-5"/>',
    distance:'<path d="M2 14h20M6 10l-4 4 4 4m12-8 4 4-4 4M4 5h1m4 0h1m4 0h1m4 0h1"/>',
    fuel:'<path d="M12 2C10 5 5 10 5 14a7 7 0 0 0 14 0c0-4-5-9-7-12Z M8 14q0 3 3 3.6"/>',
    target:'<circle cx="12" cy="12" r="7.4"/><circle cx="12" cy="12" r="2.2"/><path d="M12 2v5m0 10v5M2 12h5m10 0h5"/>',
    chevron:'<path d="M6 14.5 12 8.5l6 6"/>',
    camera:'<rect x="2" y="6" width="20" height="14" rx="3"/><path d="M8 6l1-3h6l1 3"/><circle cx="12" cy="13" r="4"/>',
    reset:'<path d="M4 5v5h5M4.5 10a8 8 0 1 1 .8 6"/>',
    events:'<path d="M9 5h12M9 12h12M9 19h12M3 5h1M3 12h1M3 19h1" stroke-width="2"/>',
    prev:'<path d="M5 5v14" stroke-width="2.3"/><path d="M19 5 8 12l11 7Z" fill="currentColor"/>',
    next:'<path d="M19 5v14" stroke-width="2.3"/><path d="M5 5l11 7-11 7Z" fill="currentColor"/>',
    play:'<path d="M7 4.95a.87.87 0 0 1 1.3-.75l11.3 7.02a.91.91 0 0 1 0 1.56L8.3 19.8a.87.87 0 0 1-1.3-.75Z" fill="currentColor" stroke-width="1"/>',
    pause:'<rect x="5.8" y="4" width="4.2" height="16" rx="1.25" fill="currentColor" stroke="none"/><rect x="14" y="4" width="4.2" height="16" rx="1.25" fill="currentColor" stroke="none"/>',
    back:'<path d="M5 3v5h5M5.2 7.7A8.6 8.6 0 1 1 3.5 14"/><text x="12" y="16" font-family="Arial" font-size="9" font-weight="bold" fill="currentColor" stroke="none" text-anchor="middle">10</text>',
    ahead:'<path d="M19 3v5h-5M18.8 7.7A8.6 8.6 0 1 0 20.5 14"/><text x="12" y="16" font-family="Arial" font-size="9" font-weight="bold" fill="currentColor" stroke="none" text-anchor="middle">10</text>',
    keyboard:'<rect x="1.5" y="5" width="21" height="14" rx="2"/><path d="M5 9h.2M9.6 9h.2m4.4 0h.2M19 9h.2M5 12.4h.2m4.4 0h.2m4.4 0h.2M19 12.4h.2M8 15.7h8"/>',
    rewind:'<path fill="currentColor" stroke-width="1" d="M11.6 5.5 2 12l9.6 6.5v-13zm10 0L12 12l9.6 6.5v-13z"/>',
    close:'<path d="M5 5l14 14M5 19 19 5"/>',
    check:'<path d="m4 12 5 5L20 6" stroke-width="2.2"/>',
    repeat:'<path d="M4 8V3m0 5h5M4 8a9 9 0 1 1-.45 7"/>'
};
function icon(name){
    return '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true">'+glyphs[name]+'</svg>';
}
function setIcon(button,name){button.querySelector('i').innerHTML=icon(name)}
document.querySelectorAll('[data-i]').forEach(node=>node.innerHTML=icon(node.dataset.i));
