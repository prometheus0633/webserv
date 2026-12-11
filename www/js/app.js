(function () {
  function prefersReducedMotion() {
    return !!(window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches);
  }

  function byId(id) {
    return document.getElementById(id);
  }

  function writeText(element, value) {
    if (element) {
      element.textContent = value;
    }
  }

  function readFormValue(formData, key) {
    var value = formData.get(key);
    return value == null ? '' : String(value).trim();
  }

  function safeUri(value) {
    return encodeURIComponent(value || '');
  }

  function initPageTransitions() {
    var body = document.body;
    if (!body || !body.classList || body.classList.contains('is-ready')) {
      return;
    }

    if (!body.classList.contains('galaxy-shell')) {
      return;
    }

    if (prefersReducedMotion()) {
      body.classList.add('is-ready');
      return;
    }

    window.requestAnimationFrame(function () {
      body.classList.add('is-ready');
    });

    function isInternalLink(anchor) {
      if (!anchor || !anchor.href) {
        return false;
      }

      if (anchor.hasAttribute('download')) {
        return false;
      }

      var rel = (anchor.getAttribute('rel') || '').toLowerCase();
      if (rel.indexOf('external') !== -1) {
        return false;
      }

      var target = (anchor.getAttribute('target') || '').toLowerCase();
      if (target && target !== '_self') {
        return false;
      }

      if (anchor.href.indexOf('mailto:') === 0 || anchor.href.indexOf('tel:') === 0) {
        return false;
      }

      return anchor.origin === window.location.origin;
    }

    document.addEventListener('click', function (event) {
      if (event.defaultPrevented) {
        return;
      }

      if (event.button !== 0) {
        return;
      }

      if (event.metaKey || event.ctrlKey || event.shiftKey || event.altKey) {
        return;
      }

      var anchor = event.target && event.target.closest ? event.target.closest('a') : null;
      if (!anchor || !isInternalLink(anchor)) {
        return;
      }

      var href = anchor.getAttribute('href') || '';
      if (!href || href.charAt(0) === '#') {
        return;
      }

      if (href.indexOf('/cgi-bin/') === 0) {
        return;
      }

      if (href.indexOf('/upload') === 0) {
        return;
      }

      var destination = anchor.href;
      if (destination === window.location.href) {
        return;
      }

      event.preventDefault();

      body.classList.add('is-leaving');
      window.setTimeout(function () {
        window.location.href = destination;
      }, 160);
    });

    window.addEventListener('pageshow', function (event) {
      if (event.persisted) {
        body.classList.remove('is-leaving');
        body.classList.add('is-ready');
      }
    });
  }

  function initStarfield() {
    var shell = document.querySelector('.starfield');
    if (!shell) {
      return;
    }

    var stars = [];
    var total = 70;
    for (var index = 0; index < total; index += 1) {
      var star = document.createElement('span');
      var size = 1 + Math.random() * 2.5;
      star.style.position = 'absolute';
      star.style.width = size + 'px';
      star.style.height = size + 'px';
      star.style.borderRadius = '50%';
      star.style.left = Math.random() * 100 + '%';
      star.style.top = Math.random() * 100 + '%';
      star.style.background = 'rgba(255,255,255,' + (0.25 + Math.random() * 0.75) + ')';
      star.style.boxShadow = '0 0 ' + (4 + Math.random() * 8) + 'px rgba(255,255,255,0.5)';
      star.style.opacity = 0.35 + Math.random() * 0.65;
      star.style.animation = 'twinkle ' + (4 + Math.random() * 5) + 's ease-in-out infinite';
      star.style.animationDelay = '-' + Math.random() * 5 + 's';
      shell.appendChild(star);
      stars.push(star);
    }

    if (!document.getElementById('starfield-motion')) {
      var style = document.createElement('style');
      style.id = 'starfield-motion';
      style.textContent = '@keyframes twinkle { 0%, 100% { transform: scale(1); opacity: .35; } 50% { transform: scale(1.35); opacity: 1; } }';
      document.head.appendChild(style);
    }
  }

  function canUseSessionStorage() {
    try {
      var testKey = 'galaxy_auth_storage_test';
      window.sessionStorage.setItem(testKey, '1');
      window.sessionStorage.removeItem(testKey);
      return true;
    } catch (error) {
      return false;
    }
  }

  function readSessionValue(key) {
    if (!canUseSessionStorage()) {
      return '';
    }

    return window.sessionStorage.getItem(key) || '';
  }

  function writeSessionValue(key, value) {
    if (canUseSessionStorage()) {
      window.sessionStorage.setItem(key, value);
    }
  }

  function removeSessionValue(key) {
    if (canUseSessionStorage()) {
      window.sessionStorage.removeItem(key);
    }
  }

  function getAuthTabId() {
    if (!canUseSessionStorage()) {
      return 'fallback';
    }

    var existingId = window.sessionStorage.getItem('galaxy_auth_tab_id');
    if (existingId) {
      return existingId;
    }

    var newId = 'tab_' + Date.now().toString(36) + '_' + Math.random().toString(36).slice(2, 8);
    window.sessionStorage.setItem('galaxy_auth_tab_id', newId);
    return newId;
  }

  function scopedCookieName(name) {
    return name + '_' + getAuthTabId().replace(/[^a-zA-Z0-9_]/g, '_');
  }

  function readCookies() {
    var cookies = {};
    var rawCookies = document.cookie ? document.cookie.split(';') : [];

    rawCookies.forEach(function (rawCookie) {
      var parts = rawCookie.split('=');
      var key = parts.shift();
      if (!key) {
        return;
      }

      try {
        cookies[key.trim()] = decodeURIComponent(parts.join('='));
      } catch (error) {
        cookies[key.trim()] = parts.join('=');
      }
    });

    return cookies;
  }

  function writeAuthCookie(name, value) {
    document.cookie = scopedCookieName(name) + '=' + safeUri(value) + '; path=/; SameSite=Lax';
  }

  function clearAuthCookie(name) {
    document.cookie = scopedCookieName(name) + '=; path=/; max-age=0';
  }

  function deleteVisibleCookies() {
    var cookies = readCookies();
    var currentPath = window.location.pathname || '/';
    var pathParts = currentPath.split('/');
    var paths = ['/'];
    var builtPath = '';

    pathParts.forEach(function (part) {
      if (!part) {
        return;
      }

      builtPath += '/' + part;
      if (paths.indexOf(builtPath) === -1) {
        paths.push(builtPath);
      }
    });

    Object.keys(cookies).forEach(function (name) {
      paths.forEach(function (path) {
        document.cookie = name + '=; path=' + path + '; expires=Thu, 01 Jan 1970 00:00:00 GMT; max-age=0; SameSite=Lax';
      });
    });
  }

  function currentAuth() {
    var cookies = readCookies();
    var sessionCookie = cookies[scopedCookieName('galaxy_session')] || '';
    var sessionParts = sessionCookie ? sessionCookie.split(':') : [];
    return {
      username: readSessionValue('galaxy_user') || sessionParts[0] || '',
      role: readSessionValue('galaxy_role') || sessionParts[1] || '',
      signedAt: readSessionValue('galaxy_signed_at') || ''
    };
  }

  function hasAuthSession() {
    return !!currentAuth().username;
  }

  function saveAuth(username, role) {
    var signedAt = new Date().toISOString();
    writeSessionValue('galaxy_user', username);
    writeSessionValue('galaxy_role', role);
    writeSessionValue('galaxy_signed_at', signedAt);
    writeSessionValue('galaxy_session', username + ':' + role);
    writeAuthCookie('galaxy_session', username + ':' + role);
    writeAuthCookie('galaxy_user', username);
    writeAuthCookie('galaxy_role', role);
  }

  function clearAuth() {
    removeSessionValue('galaxy_user');
    removeSessionValue('galaxy_role');
    removeSessionValue('galaxy_signed_at');
    removeSessionValue('galaxy_session');
    clearAuthCookie('galaxy_session');
    clearAuthCookie('galaxy_user');
    clearAuthCookie('galaxy_role');
  }

  function isAuthPage() {
    var path = window.location.pathname;
    return path === '/auth.html' || path === '/auth';
  }

  function authNextUrl() {
    var params = new URLSearchParams(window.location.search);
    var next = params.get('next') || '/index.html';
    if (next.charAt(0) !== '/' || next.indexOf('//') === 0) {
      return '/index.html';
    }
    return next;
  }

  function initAuthGate() {
    if (isAuthPage() || hasAuthSession()) {
      return true;
    }

    var requestedPath = window.location.pathname + window.location.search + window.location.hash;
    window.location.replace('/auth.html?next=' + safeUri(requestedPath));
    return false;
  }

  function renderHeaderAuthBadge() {
    var header = document.querySelector('.site-header');
    if (!header) {
      return;
    }

    var auth = currentAuth();
    var badge = header.querySelector('.auth-header-badge');
    if (!auth.username) {
      if (badge && badge.parentNode) {
        badge.parentNode.removeChild(badge);
      }
      return;
    }

    if (!badge) {
      badge = document.createElement('span');
      badge.className = 'auth-header-badge';
      badge.innerHTML = '<span>Signed in</span><strong></strong><small></small>';
      header.appendChild(badge);
    }

    writeText(badge.querySelector('strong'), auth.username);
    writeText(badge.querySelector('small'), auth.role || 'crew member');
  }

  function initAuth() {
    var form = byId('authForm');
    if (!form) {
      return;
    }

    var status = byId('authStatus');
    var cookieBox = byId('cookieBox');
    var clearButton = byId('clearCookie');
    var deleteCookiesButton = byId('deleteCookies');
    var continueButton = byId('continueSession');
    var userName = byId('authUserName');
    var userRole = byId('authUserRole');
    var userSession = byId('authUserSession');
    var usernameInput = byId('username');
    var passwordInput = byId('password');
    var roleInput = byId('role');

    function visibleAuthCookies() {
      var visibleCookieNames = [
        scopedCookieName('galaxy_session'),
        scopedCookieName('galaxy_user'),
        scopedCookieName('galaxy_role')
      ];
      var cookies = readCookies();
      return visibleCookieNames
        .filter(function (name) { return cookies[name]; })
        .map(function (name) { return name + '=' + cookies[name]; });
    }

    function renderAuthState(message) {
      var auth = currentAuth();
      var hasUser = !!auth.username;
      var scopedCookies = visibleAuthCookies();

      writeText(userName, hasUser ? auth.username : 'Guest explorer');
      writeText(userRole, hasUser ? 'Role: ' + (auth.role || 'crew member') : 'No tab session saved yet');
      writeText(userSession, hasUser ? 'Access granted until this tab closes.' : 'Server features are locked until sign-in.');
      writeText(cookieBox, scopedCookies.length ? scopedCookies.join('; ') : '(no auth cookies set for this tab yet)');
      writeText(status, message || (hasUser ? 'Authenticated. Server features are unlocked in this tab.' : 'Sign in to unlock the server features.'));
      renderHeaderAuthBadge();

      if (usernameInput && hasUser) {
        usernameInput.value = auth.username;
      }

      if (roleInput && auth.role) {
        roleInput.value = auth.role;
      }

      if (continueButton) {
        continueButton.hidden = !hasUser;
      }
    }

    form.addEventListener('submit', function (event) {
      event.preventDefault();
      var data = new FormData(form);
      var username = readFormValue(data, 'username');
      var password = readFormValue(data, 'password');
      var role = readFormValue(data, 'role') || 'pilot';

      if (!username || !password) {
        renderAuthState('Enter both a username and password to unlock the server features.');
        return;
      }

      saveAuth(username, role);
      if (passwordInput) {
        passwordInput.value = '';
      }
      renderAuthState('Signed in as ' + username + '. Redirecting to the requested feature...');
      window.setTimeout(function () {
        window.location.href = authNextUrl();
      }, 450);
    });

    if (clearButton) {
      clearButton.addEventListener('click', function () {
        clearAuth();
        if (usernameInput) {
          usernameInput.value = '';
        }
        if (passwordInput) {
          passwordInput.value = '';
        }
        renderAuthState('Signed out. Server features are locked again.');
      });
    }

    if (deleteCookiesButton) {
      deleteCookiesButton.addEventListener('click', function () {
        clearAuth();
        deleteVisibleCookies();
        if (usernameInput) {
          usernameInput.value = '';
        }
        if (passwordInput) {
          passwordInput.value = '';
        }
        renderAuthState('Deleted visible site cookies and locked the server features.');
      });
    }

    if (continueButton) {
      continueButton.addEventListener('click', function () {
        window.location.href = authNextUrl();
      });
    }

    renderAuthState();
  }

  function initMedia() {
    var form = byId('uploadForm');
    var input = byId('mediaInput');
    var dropzone = byId('mediaDropzone');
    var preview = byId('mediaPreview');
    var meta = byId('mediaMeta');
    var uploadStatus = byId('uploadStatus');
    var activeUrl = null;
    var downloadForm = byId('downloadForm');
    var downloadFileName = byId('downloadFileName');
    var downloadStatus = byId('downloadStatus');

    if (!form || !input || !preview || !meta) {
      return;
    }

    function basenameFromPath(path) {
      if (!path) {
        return '';
      }
      var clean = String(path).trim().replace(/\\/g, '/');
      if (clean.charAt(clean.length - 1) === '/') {
        clean = clean.slice(0, -1);
      }
      var parts = clean.split('/');
      return parts[parts.length - 1] || '';
    }

    function triggerServerDownload(filename) {
      var safeName = basenameFromPath(filename);
      if (!safeName) {
        writeText(downloadStatus, 'Provide a server file name first.');
        return;
      }

      var url = '/upload/' + encodeURIComponent(safeName);
      writeText(downloadStatus, 'Requesting ' + safeName + ' from server ...');
      fetch(url)
        .then(function (response) {
          if (!response.ok) {
            throw new Error('HTTP ' + response.status);
          }
          return response.blob().then(function (blob) {
            return {
              blob: blob,
              name: safeName,
              type: response.headers.get('Content-Type') || blob.type || ''
            };
          });
        })
        .then(function (result) {
          var tempUrl = URL.createObjectURL(result.blob);
          var anchor = document.createElement('a');
          anchor.href = tempUrl;
          anchor.download = result.name;
          document.body.appendChild(anchor);
          anchor.click();
          document.body.removeChild(anchor);
          window.setTimeout(function () {
            URL.revokeObjectURL(tempUrl);
          }, 800);
          var sizeKb = Math.max(1, Math.round(result.blob.size / 1024));
          writeText(meta, result.name + ' • ' + (result.type || 'unknown type') + ' • ' + sizeKb + ' KB (from server)');
          if (renderBlobPreview(result.name, result.type, result.blob)) {
            writeText(downloadStatus, 'Downloaded and previewed ' + result.name + ' from server.');
          } else {
            writeText(downloadStatus, 'Downloaded ' + result.name + ' from server (preview not supported for this type).');
          }
        })
        .catch(function (error) {
          writeText(downloadStatus, 'Download failed: ' + error.message);
        });
    }

    function resetPreview(message) {
      if (activeUrl) {
        URL.revokeObjectURL(activeUrl);
        activeUrl = null;
      }

      preview.innerHTML = '<div class="preview-placeholder">Drop or choose a file to preview it here.</div>';
      writeText(meta, message || 'No file selected.');
    }

    function renderBlobPreview(fileName, type, blob) {
      if (activeUrl) {
        URL.revokeObjectURL(activeUrl);
        activeUrl = null;
      }

      activeUrl = URL.createObjectURL(blob);
      var node = null;
      var mime = (type || '').toLowerCase();

      if (mime.indexOf('image/') === 0) {
        node = document.createElement('img');
        node.alt = fileName || 'downloaded image';
      } else if (mime.indexOf('video/') === 0) {
        node = document.createElement('video');
        node.controls = true;
        node.playsInline = true;
      } else if (mime.indexOf('audio/') === 0) {
        node = document.createElement('audio');
        node.controls = true;
      } else if (mime === 'application/pdf' || mime.indexOf('text/') === 0 || mime.indexOf('application/json') === 0) {
        node = document.createElement('iframe');
        node.setAttribute('title', fileName || 'downloaded file preview');
      }

      if (!node) {
        preview.innerHTML = '<div class="preview-placeholder">This file type is not previewable in-browser.</div>';
        return false;
      }

      node.src = activeUrl;
      node.className = 'media-preview-element';
      preview.innerHTML = '';
      preview.appendChild(node);
      return true;
    }

    function renderFile(file) {
      if (!file) {
        resetPreview();
        return;
      }

      var sizeKb = Math.max(1, Math.round(file.size / 1024));
      writeText(meta, file.name + ' • ' + (file.type || 'unknown type') + ' • ' + sizeKb + ' KB');

      var previewed = renderBlobPreview(file.name, file.type || '', file);
      if (previewed) {
        writeText(uploadStatus, 'Preview loaded locally. Submit to test the upload route.');
      } else {
        writeText(uploadStatus, 'This file type cannot be previewed, but it can still be uploaded.');
      }
    }

    input.addEventListener('change', function () {
      renderFile(this.files && this.files[0]);
    });

    form.addEventListener('submit', function (event) {
      event.preventDefault();
      var file = input.files && input.files[0];
      if (!file) {
        writeText(uploadStatus, 'Choose a file before uploading.');
        return;
      }

      writeText(uploadStatus, 'Uploading ' + file.name + ' to /upload ...');
      var payload = new FormData(form);

      fetch(form.action, {
        method: form.method || 'POST',
        body: payload
      })
        .then(function (response) {
          return response.text().then(function (text) {
            return {
              ok: response.ok,
              status: response.status,
              text: text
            };
          });
        })
        .then(function (result) {
          writeText(uploadStatus, 'HTTP ' + result.status + ' • ' + result.text);
          var uploadedMatch = /Uploaded to:\s*([^\n\r]+)/i.exec(result.text || '');
          if (uploadedMatch && downloadFileName) {
            var serverFile = basenameFromPath(uploadedMatch[1]);
            downloadFileName.value = serverFile;
            writeText(downloadStatus, 'Ready to download: ' + serverFile);
          }
        })
        .catch(function (error) {
          writeText(uploadStatus, 'Upload failed: ' + error.message);
        });
    });

    if (dropzone) {
      dropzone.addEventListener('dragover', function (event) {
        event.preventDefault();
        dropzone.classList.add('is-dragging');
      });

      dropzone.addEventListener('dragleave', function () {
        dropzone.classList.remove('is-dragging');
      });

      dropzone.addEventListener('drop', function (event) {
        event.preventDefault();
        dropzone.classList.remove('is-dragging');
        var file = event.dataTransfer && event.dataTransfer.files && event.dataTransfer.files[0];
        if (file) {
          var fileList = new DataTransfer();
          fileList.items.add(file);
          input.files = fileList.files;
          renderFile(file);
        }
      });
    }


    if (downloadForm) {
      downloadForm.addEventListener('submit', function (event) {
        event.preventDefault();
        var requested = downloadFileName ? downloadFileName.value : '';
        triggerServerDownload(requested);
      });
    }

    resetPreview();
  }

  function initLab() {
    var getForm = byId('getForm');
    var postForm = byId('postForm');
    var deleteButton = byId('deleteButton');
    var getOutput = byId('getOutput');
    var postOutput = byId('postOutput');
    var deleteOutput = byId('deleteOutput');

    var utilOutput = byId('utilOutput');
    var runEnvDump = byId('runEnvDump');
    var runHeadersEcho = byId('runHeadersEcho');
    var runCookieEcho = byId('runCookieEcho');
    var cookieSetForm = byId('cookieSetForm');
    var redirectForm = byId('redirectForm');
    var statusForm = byId('statusForm');
    var delayForm = byId('delayForm');
    var uploadInspectForm = byId('uploadInspectForm');
    var uploadInspectOutput = byId('uploadInspectOutput');

    function fetchText(url, options) {
      return fetch(url, options).then(function (response) {
        return response.text().then(function (text) {
          return {
            status: response.status,
            redirected: response.redirected,
            url: response.url,
            headers: response.headers,
            text: text
          };
        });
      });
    }

    if (getForm && getOutput) {
      getForm.addEventListener('submit', function (event) {
        event.preventDefault();
        var data = new FormData(getForm);
        var query = new URLSearchParams();
        query.set('name', readFormValue(data, 'name') || 'guest');
        query.set('topic', readFormValue(data, 'topic') || 'webserv');

        fetch('/cgi-bin/get_method.py?' + query.toString())
          .then(function (response) { return response.text(); })
          .then(function (text) {
            writeText(getOutput, text);
          })
          .catch(function (error) {
            writeText(getOutput, 'GET request failed: ' + error.message);
          });
      });
    }

    if (postForm && postOutput) {
      postForm.addEventListener('submit', function (event) {
        event.preventDefault();
        var payload = new FormData(postForm);
        var body = new URLSearchParams();
        body.set('username', readFormValue(payload, 'username'));
        body.set('message', readFormValue(payload, 'message'));

        fetch('/cgi-bin/post_method.py', {
          method: 'POST',
          headers: {
            'Content-Type': 'application/x-www-form-urlencoded; charset=UTF-8'
          },
          body: body.toString()
        })
          .then(function (response) { return response.text(); })
          .then(function (text) {
            writeText(postOutput, text);
          })
          .catch(function (error) {
            writeText(postOutput, 'POST request failed: ' + error.message);
          });
      });
    }

    if (deleteButton && deleteOutput) {
      deleteButton.addEventListener('click', function () {
        var target = byId('deleteResource');
        var resource = target ? target.value.trim() || 'testfile.txt' : 'testfile.txt';

        fetch('/cgi-bin/delete_method.py?resource=' + safeUri(resource), {
          method: 'DELETE'
        })
          .then(function (response) { return response.text(); })
          .then(function (text) {
            writeText(deleteOutput, text);
          })
          .catch(function (error) {
            writeText(deleteOutput, 'DELETE request failed: ' + error.message);
          });
      });
    }

    if (utilOutput && runEnvDump) {
      runEnvDump.addEventListener('click', function () {
        writeText(utilOutput, 'Running /cgi-bin/env_dump.py ...');
        fetchText('/cgi-bin/env_dump.py')
          .then(function (result) {
            writeText(utilOutput, 'HTTP ' + result.status + '\n\n' + result.text);
          })
          .catch(function (error) {
            writeText(utilOutput, 'env_dump failed: ' + error.message);
          });
      });
    }

    if (utilOutput && runHeadersEcho) {
      runHeadersEcho.addEventListener('click', function () {
        writeText(utilOutput, 'Running /cgi-bin/headers_echo.py ...');
        fetchText('/cgi-bin/headers_echo.py')
          .then(function (result) {
            writeText(utilOutput, 'HTTP ' + result.status + '\n\n' + result.text);
          })
          .catch(function (error) {
            writeText(utilOutput, 'headers_echo failed: ' + error.message);
          });
      });
    }

    if (utilOutput && runCookieEcho) {
      runCookieEcho.addEventListener('click', function () {
        writeText(utilOutput, 'Running /cgi-bin/cookie_echo.py ...');
        fetchText('/cgi-bin/cookie_echo.py', { credentials: 'include' })
          .then(function (result) {
            writeText(utilOutput, 'HTTP ' + result.status + '\n\n' + result.text);
          })
          .catch(function (error) {
            writeText(utilOutput, 'cookie_echo failed: ' + error.message);
          });
      });
    }

    if (utilOutput && cookieSetForm) {
      cookieSetForm.addEventListener('submit', function (event) {
        event.preventDefault();
        var data = new FormData(cookieSetForm);
        var query = new URLSearchParams();
        query.set('name', readFormValue(data, 'name') || 'galaxy_demo');
        query.set('value', readFormValue(data, 'value') || 'hello');
        var maxAge = readFormValue(data, 'max_age');
        if (maxAge) {
          query.set('max_age', maxAge);
        }

        writeText(utilOutput, 'Setting cookie via CGI ...');
        fetchText('/cgi-bin/cookie_set.py?' + query.toString(), { credentials: 'include' })
          .then(function (result) {
            writeText(utilOutput, 'HTTP ' + result.status + '\n\n' + result.text);
          })
          .catch(function (error) {
            writeText(utilOutput, 'cookie_set failed: ' + error.message);
          });
      });
    }

    if (utilOutput && redirectForm) {
      redirectForm.addEventListener('submit', function (event) {
        event.preventDefault();
        var data = new FormData(redirectForm);
        var query = new URLSearchParams();
        query.set('to', readFormValue(data, 'to') || '/index.html');
        query.set('code', readFormValue(data, 'code') || '302');

        writeText(utilOutput, 'Requesting redirect ...');
        fetchText('/cgi-bin/redirect.py?' + query.toString(), { redirect: 'manual' })
          .then(function (result) {
            var location = result.headers && result.headers.get ? result.headers.get('Location') : null;
            var note = location ? ('\nLocation: ' + location) : '';
            writeText(utilOutput, 'HTTP ' + result.status + note + '\n\n' + (result.text || '(no body)'));
            if (location) {
              window.location.href = location;
            }
          })
          .catch(function (error) {
            writeText(utilOutput, 'redirect failed: ' + error.message);
          });
      });
    }

    if (utilOutput && statusForm) {
      statusForm.addEventListener('submit', function (event) {
        event.preventDefault();
        var data = new FormData(statusForm);
        var query = new URLSearchParams();
        query.set('code', readFormValue(data, 'code') || '418');
        query.set('message', readFormValue(data, 'message') || 'CGI status test');

        writeText(utilOutput, 'Requesting CGI status ...');
        fetchText('/cgi-bin/status.py?' + query.toString())
          .then(function (result) {
            writeText(utilOutput, 'HTTP ' + result.status + '\n\n' + result.text);
          })
          .catch(function (error) {
            writeText(utilOutput, 'status failed: ' + error.message);
          });
      });
    }

    if (utilOutput && delayForm) {
      delayForm.addEventListener('submit', function (event) {
        event.preventDefault();
        var data = new FormData(delayForm);
        var query = new URLSearchParams();
        query.set('seconds', readFormValue(data, 'seconds') || '1.5');

        writeText(utilOutput, 'Running delayed CGI ...');
        fetchText('/cgi-bin/delay.py?' + query.toString())
          .then(function (result) {
            writeText(utilOutput, 'HTTP ' + result.status + '\n\n' + result.text);
          })
          .catch(function (error) {
            writeText(utilOutput, 'delay failed: ' + error.message);
          });
      });
    }

    if (uploadInspectForm && uploadInspectOutput) {
      uploadInspectForm.addEventListener('submit', function (event) {
        event.preventDefault();
        writeText(uploadInspectOutput, 'Posting multipart/form-data to /cgi-bin/upload_inspect.py ...');
        var payload = new FormData(uploadInspectForm);

        fetchText('/cgi-bin/upload_inspect.py', {
          method: 'POST',
          body: payload
        })
          .then(function (result) {
            writeText(uploadInspectOutput, 'HTTP ' + result.status + '\n\n' + result.text);
          })
          .catch(function (error) {
            writeText(uploadInspectOutput, 'upload_inspect failed: ' + error.message);
          });
      });
    }
  }

  initStarfield();
  if (!initAuthGate()) {
    return;
  }
  initPageTransitions();
  renderHeaderAuthBadge();
  initAuth();
  initMedia();
  initLab();
})();
